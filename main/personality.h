// personality.h — the editable "character" of the toy.
//
// Loaded once from /data/personality.json at boot and cached in RAM.
// personality_reload() re-reads the same file live (the serial 'reload'
// command calls it). The hot loop never touches flash.
#pragma once
#include "state.h"
#include "esp_err.h"

#define PERS_MAX_REACTIONS 32
#define PERS_MAX_ENV       16
#define PERS_STR           24   // max chars for a command / clip name

// One reaction = a face clip + a sound clip + a haptic + where to go next.
typedef struct {
    char     command[PERS_STR];  // voice command OR environment key
    char     face[PERS_STR];     // animation clip name in the asset library
    char     sound[PERS_STR];    // baby-talk audio clip ("" = silent)
    haptic_t buzz;
    state_t  next;
} reaction_t;

// Load from a LittleFS path (remembers it for reload). Returns ESP_OK or an
// esp_err_t; on failure the previous table is left untouched.
esp_err_t personality_load(const char *path);

// Re-read the last loaded path and atomically swap the tables in.
esp_err_t personality_reload(void);

// --- voice commands (index == the id registered with MultiNet) ---
int               personality_count(void);
const reaction_t *personality_get(int index);              // NULL if out of range
const reaction_t *personality_find(const char *command);   // by phrase, or NULL

// --- environmental reactions, keyed by name: "bored","sleep","wake",
//     "pickup","dizzy","hungry","blink",... ---
const reaction_t *personality_env(const char *key);        // NULL if absent
