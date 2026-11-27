// personality.c — JSON-backed reaction tables with safe live reload.
#include "personality.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "cJSON.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "personality";

// Two tables plus their scratch doubles. We parse into the scratch copies,
// then swap under a mutex so a reload can't be seen half-applied.
static reaction_t s_cmds[PERS_MAX_REACTIONS];
static int        s_ncmds;
static reaction_t s_envs[PERS_MAX_ENV];
static int        s_nenvs;

static char              s_path[128];
static SemaphoreHandle_t s_lock;

static void ensure_lock(void) {
    if (!s_lock) s_lock = xSemaphoreCreateMutex();
}

// --- small field helpers (missing fields get sane defaults) ---
static void copy_str(char *dst, const cJSON *obj, const char *key, const char *dflt) {
    const cJSON *f = cJSON_GetObjectItemCaseSensitive(obj, key);
    const char *v = (cJSON_IsString(f) && f->valuestring) ? f->valuestring : dflt;
    strncpy(dst, v, PERS_STR - 1);
    dst[PERS_STR - 1] = '\0';
}

static void parse_reaction(const cJSON *obj, const char *name, reaction_t *out) {
    strncpy(out->command, name, PERS_STR - 1);
    out->command[PERS_STR - 1] = '\0';
    copy_str(out->face,  obj, "face",  "blink");
    copy_str(out->sound, obj, "sound", "");
    char buf[PERS_STR];
    copy_str(buf, obj, "buzz", "none");  out->buzz = haptic_from_str(buf);
    copy_str(buf, obj, "next", "idle");  out->next = state_from_str(buf);
}

// Parse a JSON string into the scratch tables; swap in on success.
static esp_err_t load_from_text(const char *text) {
    cJSON *root = cJSON_Parse(text);
    if (!root) {
        ESP_LOGE(TAG, "JSON parse failed near: %.40s", cJSON_GetErrorPtr());
        return ESP_ERR_INVALID_ARG;
    }

    // Static scratch, NOT stack: these arrays are ~3.8 KB and would overflow
    // the main task stack. Loads are serialized (boot, then console 'reload'),
    // so one shared scratch buffer is safe.
    static reaction_t cmds[PERS_MAX_REACTIONS];  int ncmds = 0;
    static reaction_t envs[PERS_MAX_ENV];        int nenvs = 0;

    const cJSON *commands = cJSON_GetObjectItemCaseSensitive(root, "commands");
    const cJSON *item;
    cJSON_ArrayForEach(item, commands) {
        if (ncmds >= PERS_MAX_REACTIONS) { ESP_LOGW(TAG, "command table full"); break; }
        const cJSON *say = cJSON_GetObjectItemCaseSensitive(item, "say");
        if (!cJSON_IsString(say) || !say->valuestring) continue;
        parse_reaction(item, say->valuestring, &cmds[ncmds++]);
    }

    const cJSON *env = cJSON_GetObjectItemCaseSensitive(root, "environment");
    const cJSON *e;
    cJSON_ArrayForEach(e, env) {   // iterates object members; e->string is the key
        if (nenvs >= PERS_MAX_ENV) { ESP_LOGW(TAG, "env table full"); break; }
        if (!e->string) continue;
        parse_reaction(e, e->string, &envs[nenvs++]);
    }
    cJSON_Delete(root);

    if (ncmds == 0) {
        ESP_LOGE(TAG, "no commands parsed; keeping previous table");
        return ESP_ERR_INVALID_SIZE;
    }

    ensure_lock();
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memcpy(s_cmds, cmds, sizeof(reaction_t) * ncmds);  s_ncmds = ncmds;
    memcpy(s_envs, envs, sizeof(reaction_t) * nenvs);  s_nenvs = nenvs;
    xSemaphoreGive(s_lock);

    ESP_LOGI(TAG, "loaded %d commands, %d environmental reactions", ncmds, nenvs);
    return ESP_OK;
}

static esp_err_t read_file(const char *path, char **out) {
    FILE *f = fopen(path, "rb");
    if (!f) { ESP_LOGE(TAG, "open %s failed", path); return ESP_ERR_NOT_FOUND; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 32 * 1024) { fclose(f); return ESP_ERR_INVALID_SIZE; }
    char *buf = malloc(n + 1);
    if (!buf) { fclose(f); return ESP_ERR_NO_MEM; }
    size_t rd = fread(buf, 1, n, f);
    fclose(f);
    buf[rd] = '\0';
    *out = buf;
    return ESP_OK;
}

esp_err_t personality_load(const char *path) {
    strncpy(s_path, path, sizeof(s_path) - 1);
    s_path[sizeof(s_path) - 1] = '\0';
    char *text = NULL;
    esp_err_t err = read_file(s_path, &text);
    if (err != ESP_OK) return err;
    err = load_from_text(text);
    free(text);
    return err;
}

esp_err_t personality_reload(void) {
    if (!s_path[0]) return ESP_ERR_INVALID_STATE;
    ESP_LOGI(TAG, "reloading %s", s_path);
    return personality_load(s_path);
}

int personality_count(void) { return s_ncmds; }

const reaction_t *personality_get(int index) {
    if (index < 0 || index >= s_ncmds) return NULL;
    return &s_cmds[index];
}

const reaction_t *personality_find(const char *command) {
    for (int i = 0; i < s_ncmds; i++)
        if (strcmp(s_cmds[i].command, command) == 0) return &s_cmds[i];
    return NULL;
}

const reaction_t *personality_env(const char *key) {
    for (int i = 0; i < s_nenvs; i++)
        if (strcmp(s_envs[i].command, key) == 0) return &s_envs[i];
    return NULL;
}
