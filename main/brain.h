// brain.h — the behavior state machine (port of the Python brain.py model).
//
// Drive it from one place: feed it input events, call brain_tick() often, and
// it decides what face/sound/haptic to play via board.c. It owns the state,
// the mood, the idle interjections (blink/bored/lonely), the day-night sleep
// cycle, and reaction priority/preemption.
#pragma once
#include "state.h"

void    brain_init(uint32_t now_ms);
void    brain_handle_event(const event_t *ev, uint32_t now_ms);
void    brain_tick(uint32_t now_ms);     // call every ~20 ms from the main loop
state_t brain_state(void);
mood_t  brain_mood(void);
