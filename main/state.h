// state.h — shared types for the whole firmware.
// Keep this tiny and dependency-free; everything includes it.
#pragma once
#include <stdint.h>

// Top-level behavior states. Everything flows back to ST_IDLE.
typedef enum {
    ST_SLEEP = 0,   // eyes closed, slow breathing glow
    ST_IDLE,        // awake: blinks, looks around, idle chirps
    ST_LISTENING,   // attentive; a MultiNet command window is open
    ST_REACTING,    // playing one reaction clip, then -> next_state
} state_t;

// A persistent disposition that colors idle behavior.
typedef enum {
    MOOD_NEUTRAL = 0,
    MOOD_HAPPY,
    MOOD_SLEEPY,
    MOOD_DIZZY,
    MOOD_HUNGRY,
    MOOD_BORED,
} mood_t;

// Haptic motor patterns (board.c turns these into motor pulses).
typedef enum {
    BUZZ_NONE = 0,
    BUZZ_SHORT,
    BUZZ_DOUBLE,
    BUZZ_PULSE,
} haptic_t;

// Inputs the brain reacts to. EV_COMMAND carries a command index in `arg`.
typedef enum {
    EV_NONE = 0,
    EV_PICKUP,       // IMU: lifted
    EV_PUTDOWN,      // IMU: set back down
    EV_TAP,          // touch or knock
    EV_SHAKE_SOFT,   // IMU: gentle shake
    EV_SHAKE_HARD,   // IMU: vigorous shake
    EV_FLIP,         // IMU: upside-down
    EV_STILL,        // IMU: motionless a long time
    EV_BATTERY_LOW,  // PMIC
    EV_COMMAND,      // MultiNet matched; arg = reaction index
} event_type_t;

typedef struct {
    event_type_t type;
    int32_t      arg;
} event_t;

// String->enum helpers shared by the JSON loader and console.
haptic_t haptic_from_str(const char *s);
state_t  state_from_str(const char *s);
const char *state_name(state_t s);
