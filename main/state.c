// state.c — string<->enum helpers.
#include "state.h"
#include <string.h>

haptic_t haptic_from_str(const char *s) {
    if (!s) return BUZZ_NONE;
    if (!strcmp(s, "short"))  return BUZZ_SHORT;
    if (!strcmp(s, "double")) return BUZZ_DOUBLE;
    if (!strcmp(s, "pulse"))  return BUZZ_PULSE;
    return BUZZ_NONE;
}

state_t state_from_str(const char *s) {
    if (!s) return ST_IDLE;
    if (!strcmp(s, "sleep"))     return ST_SLEEP;
    if (!strcmp(s, "listening")) return ST_LISTENING;
    if (!strcmp(s, "reacting"))  return ST_REACTING;
    return ST_IDLE;
}

const char *state_name(state_t s) {
    switch (s) {
    case ST_SLEEP:     return "sleep";
    case ST_IDLE:      return "idle";
    case ST_LISTENING: return "listening";
    case ST_REACTING:  return "reacting";
    default:           return "?";
    }
}
