#include "picturemobver/pmv_tags.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int count_assignment(void *user_data, const pmv_tag_assignment *assignment)
{
    int *count = (int *)user_data;
    if (assignment->tag_name == NULL || assignment->file_path == NULL) return 0;
    ++*count;
    return 1;
}

int main(void)
{
    const char *database_path = "pmv_tags_test.db";
    const char *file_path = "C:/library/image.png";
    pmv_tag_store *store = NULL;
    int count = 0;

    remove(database_path);
    if (pmv_tag_store_open(database_path, &store) != PMV_OK) return 1;
    if (pmv_tag_store_assign(store, file_path, "", "blue_hair", PMV_TAG_LOCAL, NULL) != PMV_OK) return 2;
    if (pmv_tag_store_assign(store, file_path, "character", "alice", PMV_TAG_PROVIDER, "danbooru") != PMV_OK) return 3;
    if (pmv_tag_store_assign(store, file_path, "", "blue_hair", PMV_TAG_LOCAL, NULL) != PMV_OK) return 4;
    if (pmv_tag_store_visit(store, file_path, count_assignment, &count) != PMV_OK || count != 2) return 5;
    if (pmv_tag_store_clear(store, file_path, PMV_TAG_LOCAL) != PMV_OK) return 6;
    count = 0;
    if (pmv_tag_store_visit(store, file_path, count_assignment, &count) != PMV_OK || count != 1) return 7;
    if (pmv_tag_store_remove(store, file_path, "character", "alice", PMV_TAG_PROVIDER, "danbooru") != PMV_OK) return 8;
    count = 0;
    if (pmv_tag_store_visit(store, file_path, count_assignment, &count) != PMV_OK || count != 0) return 9;

    pmv_tag_store_close(store);
    remove(database_path);
    remove("pmv_tags_test.db-wal");
    remove("pmv_tags_test.db-shm");
    return 0;
}
