// settings.c — see settings.h.
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_log.h"

static const char *TAG = "settings";

// Defaults — used when the file (or a field) is absent, so the toy works even
// with no settings.json.
settings_t g_settings = {
    .sensitivity = 1.0f,
    .shake_soft = 10.0f, .shake_hard = 18.0f, .move = 2.5f,
    .gyro_move = 60.0f,  .flip_z = 6.0f,
    .still_before_pickup_ms = 800, .pickup_cooldown_ms = 1500, .shake_cooldown_ms = 800,
    .audio_volume = 85,
};

static char s_path[128];

static float jnum(const cJSON *o, const char *k, float dflt) {
    const cJSON *f = cJSON_GetObjectItemCaseSensitive(o, k);
    return (o && cJSON_IsNumber(f)) ? (float)f->valuedouble : dflt;
}

static esp_err_t read_file(const char *path, char **out) {
    FILE *f = fopen(path, "rb");
    if (!f) return ESP_ERR_NOT_FOUND;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 8 * 1024) { fclose(f); return ESP_ERR_INVALID_SIZE; }
    char *buf = malloc(n + 1);
    if (!buf) { fclose(f); return ESP_ERR_NO_MEM; }
    size_t rd = fread(buf, 1, n, f); fclose(f); buf[rd] = '\0';
    *out = buf;
    return ESP_OK;
}

esp_err_t settings_load(const char *path) {
    strncpy(s_path, path, sizeof(s_path) - 1);
    s_path[sizeof(s_path) - 1] = '\0';

    char *text = NULL;
    if (read_file(path, &text) != ESP_OK) {
        ESP_LOGW(TAG, "no %s — keeping current values", path);
        return ESP_ERR_NOT_FOUND;
    }
    cJSON *root = cJSON_Parse(text);
    free(text);
    if (!root) { ESP_LOGE(TAG, "parse failed — keeping current values"); return ESP_ERR_INVALID_ARG; }

    const cJSON *imu = cJSON_GetObjectItemCaseSensitive(root, "imu");
    const cJSON *aud = cJSON_GetObjectItemCaseSensitive(root, "audio");

    settings_t s = g_settings;   // start from current, override what's present
    if (imu) {
        s.sensitivity = jnum(imu, "sensitivity", 1.0f);
        s.shake_soft  = jnum(imu, "shake_soft", 10.0f);
        s.shake_hard  = jnum(imu, "shake_hard", 18.0f);
        s.move        = jnum(imu, "move", 2.5f);
        s.gyro_move   = jnum(imu, "gyro_move", 60.0f);
        s.flip_z      = jnum(imu, "flip_z", 6.0f);
        s.still_before_pickup_ms = (uint32_t)jnum(imu, "still_before_pickup_ms", 800);
        s.pickup_cooldown_ms     = (uint32_t)jnum(imu, "pickup_cooldown_ms", 1500);
        s.shake_cooldown_ms      = (uint32_t)jnum(imu, "shake_cooldown_ms", 800);
    }
    if (aud) s.audio_volume = (int)jnum(aud, "volume", 85);
    cJSON_Delete(root);

    g_settings = s;   // publish (field reads are atomic; a reload can't half-apply a value)
    ESP_LOGI(TAG, "loaded: sens=%.2f shake_soft=%.1f shake_hard=%.1f move=%.1f gyro=%.0f vol=%d",
             s.sensitivity, s.shake_soft, s.shake_hard, s.move, s.gyro_move, s.audio_volume);
    return ESP_OK;
}

esp_err_t settings_reload(void) {
    if (!s_path[0]) return ESP_ERR_INVALID_STATE;
    return settings_load(s_path);
}

bool settings_set(const char *key, float v) {
    if      (!strcmp(key, "sensitivity")) g_settings.sensitivity = v;
    else if (!strcmp(key, "shake_soft"))  g_settings.shake_soft = v;
    else if (!strcmp(key, "shake_hard"))  g_settings.shake_hard = v;
    else if (!strcmp(key, "move"))        g_settings.move = v;
    else if (!strcmp(key, "gyro_move"))   g_settings.gyro_move = v;
    else if (!strcmp(key, "flip_z"))      g_settings.flip_z = v;
    else if (!strcmp(key, "still_before_pickup_ms")) g_settings.still_before_pickup_ms = (uint32_t)v;
    else if (!strcmp(key, "pickup_cooldown_ms"))     g_settings.pickup_cooldown_ms = (uint32_t)v;
    else if (!strcmp(key, "shake_cooldown_ms"))      g_settings.shake_cooldown_ms = (uint32_t)v;
    else if (!strcmp(key, "volume"))      g_settings.audio_volume = (int)v;
    else return false;
    return true;
}
