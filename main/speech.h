// speech.h — ESP-SR (AFE + optional WakeNet + MultiNet) wrapped behind three
// calls. The rest of the app never sees an ESP-SR type.
#pragma once
#include "esp_err.h"

// Load models, register the personality's commands with MultiNet, and start
// the audio feed + detect tasks. Call after personality_load() and board_init().
esp_err_t speech_init(void);

// Re-register MultiNet's command list from the (reloaded) personality table.
// Safe to call at runtime; it briefly pauses detection while swapping.
void speech_reload_commands(void);

// Non-blocking: return the reaction index of a freshly recognized command,
// or -1 if none is waiting. Drain this each main-loop tick.
int speech_poll(void);
