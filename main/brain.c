// brain.c — see brain.h.
#include "brain.h"
#include "personality.h"
#include "board.h"
#include "anim.h"
#include "esp_log.h"
#include "esp_random.h"
#include <stdlib.h>

static const char *TAG = "brain";

// --- tunables (ms) ---
#define LISTEN_WINDOW_MS   3000   // how long a gesture keeps the voice window open
#define BORED_MS          180000  // 3 min idle -> a sigh
#define LONELY_MS         600000  // 10 min idle -> an attention call
#define BLINK_MIN_MS        2000
#define BLINK_MAX_MS        6000
#define REACT_FALLBACK_MS   1500  // used if the board can't report a clip length

// Reaction priorities: a new reaction only interrupts one of equal-or-lower
// priority. Idle interjections never stomp a command; a hard shake stomps all.
enum { PRIO_IDLE = 0, PRIO_AMBIENT = 1, PRIO_COMMAND = 2, PRIO_URGENT = 3 };

static state_t  s_state;
static mood_t   s_mood;
static uint32_t s_now;
static uint32_t s_last_interaction;
static uint32_t s_react_end;
static uint32_t s_listen_end;
static uint32_t s_next_blink;
static int      s_cur_prio;
static state_t  s_react_next;
static bool     s_was_night;
static bool     s_attentive;

static uint32_t rand_between(uint32_t lo, uint32_t hi) {
    return lo + (esp_random() % (hi - lo));
}

// Play a reaction if its priority earns the stage. Returns true if it played.
static bool play(const reaction_t *r, int prio) {
    if (!r) return false;
    if (s_state == ST_REACTING && prio < s_cur_prio) return false;

    uint32_t dur = anim_play(r->face);            // engine returns the hold time (ms)
    if (dur == 0) dur = REACT_FALLBACK_MS;        // clip missing -> fallback
    if (r->sound[0]) board_play_sound(r->sound);
    board_haptic(r->buzz);

    s_state      = ST_REACTING;
    s_cur_prio   = prio;
    s_react_end  = s_now + dur;
    s_react_next = r->next;
    ESP_LOGI(TAG, "react '%s' (%ums, prio %d) -> %s",
             r->command, (unsigned)dur, prio, state_name(r->next));
    return true;
}

static void play_env(const char *key, int prio) {
    play(personality_env(key), prio);
}

static void open_listen_window(void) {
    s_state = ST_LISTENING;
    s_listen_end = s_now + LISTEN_WINDOW_MS;
    s_attentive = true;
    board_set_eyes_attentive();
}

void brain_init(uint32_t now_ms) {
    s_now = now_ms;
    s_state = ST_IDLE;
    s_mood = MOOD_NEUTRAL;
    s_last_interaction = now_ms;
    s_next_blink = now_ms + rand_between(BLINK_MIN_MS, BLINK_MAX_MS);
    s_cur_prio = PRIO_IDLE;
    s_was_night = board_is_night();
}

void brain_handle_event(const event_t *ev, uint32_t now_ms) {
    s_now = now_ms;
    s_last_interaction = now_ms;

    switch (ev->type) {
    case EV_PICKUP:
        if (s_state == ST_SLEEP) play_env("wake", PRIO_AMBIENT);
        play_env("pickup", PRIO_AMBIENT);   // its next_state == "listening"
        break;
    case EV_TAP:
        open_listen_window();                // a tap opens the command window
        break;
    case EV_SHAKE_SOFT:
        s_mood = MOOD_HAPPY;
        play_env("giggle", PRIO_AMBIENT);
        break;
    case EV_SHAKE_HARD:
        s_mood = MOOD_DIZZY;
        play_env("dizzy", PRIO_URGENT);
        break;
    case EV_FLIP:
        play_env("flip", PRIO_URGENT);
        break;
    case EV_BATTERY_LOW:
        s_mood = MOOD_HUNGRY;
        board_set_brightness_low();
        play_env("hungry", PRIO_AMBIENT);
        break;
    case EV_COMMAND:
        // Honor commands while the listen window (opened by a tap/pickup) is
        // open — even if a brief ack animation is still playing. This is what
        // keeps the TV from setting him off.
        if ((int32_t)(now_ms - s_listen_end) < 0) {
            const reaction_t *r = personality_get(ev->arg);
            if (r) { s_mood = MOOD_HAPPY; play(r, PRIO_COMMAND); }
        } else {
            ESP_LOGI(TAG, "command %ld ignored — listen window closed", (long)ev->arg);
        }
        break;
    case EV_PUTDOWN:
    case EV_STILL:
    case EV_NONE:
    default:
        break;
    }
}

void brain_tick(uint32_t now_ms) {
    s_now = now_ms;

    // Finish an in-flight reaction and move to its declared next state.
    if (s_state == ST_REACTING && now_ms >= s_react_end) {
        s_cur_prio = PRIO_IDLE;
        if (s_react_next == ST_LISTENING)  open_listen_window();
        else                               s_state = s_react_next;
        if (s_state == ST_IDLE) s_last_interaction = now_ms;
    }

    // Listening window expiry: back to idle if we were still waiting.
    if (s_state == ST_LISTENING && now_ms >= s_listen_end) {
        s_state = ST_IDLE;
        s_last_interaction = now_ms;
    }
    // Drop the attentive look once the window closes, whatever state we're in.
    if (s_attentive && (int32_t)(now_ms - s_listen_end) >= 0) {
        board_set_eyes_neutral();
        s_attentive = false;
    }

    // Day -> night / night -> morning transitions.
    bool night = board_is_night();
    if (night && !s_was_night && s_state == ST_IDLE) play_env("sleep", PRIO_AMBIENT);
    if (!night && s_was_night && s_state == ST_SLEEP) play_env("wake",  PRIO_AMBIENT);
    s_was_night = night;

    if (s_state == ST_IDLE) {
        uint32_t idle_for = now_ms - s_last_interaction;

        if (night) {
            play_env("sleep", PRIO_IDLE);            // drift off at night
        } else if (idle_for >= LONELY_MS) {
            s_mood = MOOD_BORED;
            play_env("lonely", PRIO_IDLE);
            s_last_interaction = now_ms - BORED_MS;  // nag again after BORED_MS
        } else if (idle_for >= BORED_MS) {
            s_mood = MOOD_BORED;
            play_env("bored", PRIO_IDLE);
            s_last_interaction = now_ms;             // one sigh, then reset the clock
        } else if (now_ms >= s_next_blink) {
            play_env("blink", PRIO_IDLE);
            s_next_blink = now_ms + rand_between(BLINK_MIN_MS, BLINK_MAX_MS);
        }
    }

    anim_tick(now_ms);         // advance + draw the current clip frame
}

state_t brain_state(void) { return s_state; }
mood_t  brain_mood(void)  { return s_mood; }
