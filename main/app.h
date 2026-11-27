// app.h — tiny glue so board/speech/console can hand events to the main loop.
#pragma once
#include "state.h"
#include <stdbool.h>

// Post an input event to the brain's event queue (non-blocking, safe from
// any task). Used by the sensor poll, the speech task, and the console.
bool app_post_event(const event_t *ev);

// Milliseconds since boot.
uint32_t app_now_ms(void);
