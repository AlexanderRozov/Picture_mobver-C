#include "picturemobver/pmv_tags.h"

#include <sqlite3.h>
#include <stdlib.h>
#include <string.h>

struct pmv_tag_store {
    sqlite3 *database;
};

static pmv_status execute_sql(sqlite3 *database, const char *sql)
{
    return sqlite3_exec(database, sql, NULL, NULL, NULL) == SQLITE_OK
        ? PMV_OK : PMV_ERROR_STORAGE;
}

static int valid_origin(pmv_tag_origin origin)
{
    return origin == PMV_TAG_LOCAL || origin == PMV_TAG_PROVIDER;
}

pmv_status pmv_tag_store_open(const char *database_path, pmv_tag_store **out_store)
{
    pmv_tag_store *store;
    const char *schema =
        "CREATE TABLE IF NOT EXISTS local_tag_assignments ("
        "file_path TEXT NOT NULL,"
        "tag_namespace TEXT NOT NULL DEFAULT '',"
        "tag_name TEXT NOT NULL,"
        "origin INTEGER NOT NULL CHECK(origin IN (0,1)),"
        "source_id TEXT NOT NULL DEFAULT '',"
        "assigned_at_unix_ms INTEGER NOT NULL,"
        "PRIMARY KEY(file_path, tag_namespace, tag_name, origin, source_id));"
        "CREATE INDEX IF NOT EXISTS ix_local_tag_assignments_path "
        "ON local_tag_assignments(file_path);";

    if (database_path == NULL || database_path[0] == '\0' || out_store == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;
    *out_store = NULL;

    store = (pmv_tag_store *)calloc(1, sizeof(*store));
    if (store == NULL)
        return PMV_ERROR_OUT_OF_MEMORY;

    if (sqlite3_open_v2(database_path, &store->database,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, NULL) != SQLITE_OK) {
        if (store->database != NULL) sqlite3_close(store->database);
        free(store);
        return PMV_ERROR_STORAGE;
    }

    sqlite3_busy_timeout(store->database, 5000);
    if (execute_sql(store->database, "PRAGMA journal_mode=WAL;") != PMV_OK ||
        execute_sql(store->database, "PRAGMA synchronous=FULL;") != PMV_OK ||
        execute_sql(store->database, schema) != PMV_OK) {
        sqlite3_close(store->database);
        free(store);
        return PMV_ERROR_STORAGE;
    }

    *out_store = store;
    return PMV_OK;
}

void pmv_tag_store_close(pmv_tag_store *store)
{
    if (store == NULL) return;
    if (store->database != NULL) sqlite3_close(store->database);
    free(store);
}

pmv_status pmv_tag_store_assign(
    pmv_tag_store *store, const char *file_path, const char *tag_namespace,
    const char *tag_name, pmv_tag_origin origin, const char *source_id)
{
    static const char sql[] =
        "INSERT OR IGNORE INTO local_tag_assignments "
        "(file_path,tag_namespace,tag_name,origin,source_id,assigned_at_unix_ms) "
        "VALUES(?1,?2,?3,?4,?5,"
        "CAST((julianday('now') - 2440587.5) * 86400000 AS INTEGER));";
    sqlite3_stmt *statement = NULL;
    int result;

    if (store == NULL || file_path == NULL || file_path[0] == '\0' ||
        tag_name == NULL || tag_name[0] == '\0' || !valid_origin(origin) ||
        (origin == PMV_TAG_PROVIDER && (source_id == NULL || source_id[0] == '\0')))
        return PMV_ERROR_INVALID_ARGUMENT;

    result = sqlite3_prepare_v2(store->database, sql, -1, &statement, NULL);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 1, file_path, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 2,
        tag_namespace != NULL ? tag_namespace : "", -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 3, tag_name, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_int(statement, 4, (int)origin);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 5,
        source_id != NULL ? source_id : "", -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_step(statement);
    sqlite3_finalize(statement);
    return result == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_tag_store_remove(
    pmv_tag_store *store, const char *file_path, const char *tag_namespace,
    const char *tag_name, pmv_tag_origin origin, const char *source_id)
{
    static const char sql[] =
        "DELETE FROM local_tag_assignments WHERE file_path=?1 AND tag_namespace=?2 "
        "AND tag_name=?3 AND origin=?4 AND source_id=?5;";
    sqlite3_stmt *statement = NULL;
    int result;

    if (store == NULL || file_path == NULL || tag_name == NULL || !valid_origin(origin))
        return PMV_ERROR_INVALID_ARGUMENT;

    result = sqlite3_prepare_v2(store->database, sql, -1, &statement, NULL);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 1, file_path, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 2,
        tag_namespace != NULL ? tag_namespace : "", -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 3, tag_name, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_int(statement, 4, (int)origin);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 5,
        source_id != NULL ? source_id : "", -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_step(statement);
    sqlite3_finalize(statement);
    return result == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_tag_store_clear(
    pmv_tag_store *store, const char *file_path, pmv_tag_origin origin)
{
    static const char sql[] =
        "DELETE FROM local_tag_assignments WHERE file_path=?1 AND origin=?2;";
    sqlite3_stmt *statement = NULL;
    int result;

    if (store == NULL || file_path == NULL || !valid_origin(origin))
        return PMV_ERROR_INVALID_ARGUMENT;

    result = sqlite3_prepare_v2(store->database, sql, -1, &statement, NULL);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 1, file_path, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_int(statement, 2, (int)origin);
    if (result == SQLITE_OK) result = sqlite3_step(statement);
    sqlite3_finalize(statement);
    return result == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_tag_store_visit(
    pmv_tag_store *store, const char *file_path, pmv_tag_visit_fn visitor, void *user_data)
{
    static const char sql[] =
        "SELECT tag_namespace,tag_name,origin,source_id,assigned_at_unix_ms "
        "FROM local_tag_assignments WHERE file_path=?1 "
        "ORDER BY origin,source_id,tag_namespace,tag_name;";
    sqlite3_stmt *statement = NULL;
    int result;

    if (store == NULL || file_path == NULL || visitor == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;

    result = sqlite3_prepare_v2(store->database, sql, -1, &statement, NULL);
    if (result == SQLITE_OK) result = sqlite3_bind_text(statement, 1, file_path, -1, SQLITE_TRANSIENT);
    while (result == SQLITE_OK && (result = sqlite3_step(statement)) == SQLITE_ROW) {
        pmv_tag_assignment assignment;
        memset(&assignment, 0, sizeof(assignment));
        assignment.struct_size = (uint32_t)sizeof(assignment);
        assignment.file_path = file_path;
        assignment.tag_namespace = (const char *)sqlite3_column_text(statement, 0);
        assignment.tag_name = (const char *)sqlite3_column_text(statement, 1);
        assignment.origin = (pmv_tag_origin)sqlite3_column_int(statement, 2);
        assignment.source_id = (const char *)sqlite3_column_text(statement, 3);
        assignment.assigned_at_unix_ms = sqlite3_column_int64(statement, 4);
        if (!visitor(user_data, &assignment)) {
            sqlite3_finalize(statement);
            return PMV_OK;
        }
        result = SQLITE_OK;
    }
    sqlite3_finalize(statement);
    return result == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}
