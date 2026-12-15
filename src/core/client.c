#include "internal.h"

#include <stdlib.h>
#include <string.h>

static const uint32_t PMV_DEFAULT_PARALLEL_DOWNLOADS = 3U;
static const uint32_t PMV_DEFAULT_MAX_ATTEMPTS = 5U;
static const uint32_t PMV_DEFAULT_TIMEOUT_MS = 30000U;
static const char PMV_DEFAULT_USER_AGENT[] = "PictureMobver-C/0.1";

char *pmv_string_duplicate(const char *value)
{
    size_t length;
    char *copy;

    if (value == NULL) return NULL;
    length = strlen(value) + 1U;
    copy = (char *)malloc(length);
    if (copy != NULL) memcpy(copy, value, length);
    return copy;
}

void pmv_config_init(pmv_config *config)
{
    if (config == NULL) return;
    config->struct_size = (uint32_t)sizeof(*config);
    config->max_parallel_downloads = PMV_DEFAULT_PARALLEL_DOWNLOADS;
    config->max_attempts = PMV_DEFAULT_MAX_ATTEMPTS;
    config->request_timeout_ms = PMV_DEFAULT_TIMEOUT_MS;
    config->data_directory = NULL;
    config->user_agent = PMV_DEFAULT_USER_AGENT;
}

pmv_status pmv_create(const pmv_config *config, pmv_client **out_client)
{
    pmv_config defaults;
    const pmv_config *selected;
    pmv_client *client;

    if (out_client == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    *out_client = NULL;
    pmv_config_init(&defaults);
    selected = config != NULL ? config : &defaults;

    if (selected->struct_size != 0U &&
        selected->struct_size < (uint32_t)sizeof(pmv_config)) {
        return PMV_ERROR_INVALID_ARGUMENT;
    }
    if (selected->max_parallel_downloads > 64U ||
        selected->max_attempts > 20U) {
        return PMV_ERROR_INVALID_ARGUMENT;
    }

    client = (pmv_client *)calloc(1U, sizeof(*client));
    if (client == NULL) return PMV_ERROR_OUT_OF_MEMORY;

    client->max_parallel_downloads = selected->max_parallel_downloads != 0U
        ? selected->max_parallel_downloads : defaults.max_parallel_downloads;
    client->max_attempts = selected->max_attempts != 0U
        ? selected->max_attempts : defaults.max_attempts;
    client->request_timeout_ms = selected->request_timeout_ms != 0U
        ? selected->request_timeout_ms : defaults.request_timeout_ms;
    client->data_directory = pmv_string_duplicate(selected->data_directory);
    client->user_agent = pmv_string_duplicate(
        selected->user_agent != NULL ? selected->user_agent : defaults.user_agent);

    if ((selected->data_directory != NULL && client->data_directory == NULL) ||
        client->user_agent == NULL) {
        pmv_destroy(client);
        return PMV_ERROR_OUT_OF_MEMORY;
    }

    client->last_error[0] = '\0';
    *out_client = client;
    return PMV_OK;
}

void pmv_destroy(pmv_client *client)
{
    size_t index;
    if (client == NULL) return;
    for (index = 0U; index < client->provider_count; ++index) {
        pmv_provider_destroy_internal(client->providers[index]);
    }
    free(client->providers);
    free(client->data_directory);
    free(client->user_agent);
    free(client);
}

pmv_version pmv_get_version(void)
{
    const pmv_version version = {
        PMV_VERSION_MAJOR, PMV_VERSION_MINOR, PMV_VERSION_PATCH
    };
    return version;
}

const char *pmv_last_error(const pmv_client *client)
{
    return client != NULL ? client->last_error : "";
}
