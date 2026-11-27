// settings.h — runtime-tunable knobs. Loaded from /data/settings.json, hot-
// reloadable with the console 'reload', and live-tweakable with 'set <key> <v>'.
//
// g_settings holds BASE values; the master 'sensitivity' is applied where the
// thresholds are used (so `set sensitivity 0.6` takes effect immediately).
#pragma once
#include "state.h"
#include "esp_err.h"
#include <stdbool.h>

typedef struct {
    float    sensitivity;            // master knob: higher = triggers more easily
    float    shake_soft, shake_hard, move, gyro_move, flip_z;  // base thresholds
    uint32_t still_before_pickup_ms, pickup_cooldown_ms, shake_cooldown_ms;
    int      audio_volume;           // 0..100
} settings_t;

extern settings_t g_settings;   // live; safe to read from any task

esp_err_t settings_load(const char *path);   // parse + apply; remembers path
esp_err_t settings_reload(void);              // re-read the same file

// Set one field by name (the console 'set' command). Keys: sensitivity,
// shake_soft, shake_hard, move, gyro_move, flip_z, still_before_pickup_ms,
// pickup_cooldown_ms, shake_cooldown_ms, volume. Returns false on unknown key.
bool settings_set(const char *key, float value);
