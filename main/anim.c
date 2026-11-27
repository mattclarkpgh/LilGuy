// anim.c — see anim.h.
#include "anim.h"
#include "board.h"
#include "app.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "cJSON.h"
#include "esp_log.h"

static const char *TAG = "anim";

#define ANIM_MAX_FRAMES 32
#define ANIM_CACHE      20
#define MIN_LOOP_MS     2500   // a looping clip runs whole cycles to at least this
#define IDLE_CLIP       "idle"

typedef struct {
    int           fps;
    bool          loop;
    int           n;
    face_params_t f[ANIM_MAX_FRAMES];
} anim_track_t;

static struct {
    char        name[24];
    anim_track_t track;
    bool        used;
} s_cache[ANIM_CACHE];

static char               s_dir[96];
static const anim_track_t *s_cur;     // currently playing track
static uint32_t           s_start;    // when it started (ms)
static uint32_t           s_end;      // when to auto-return to idle (if s_has_end)
static bool               s_has_end;

// --- JSON field helpers ----------------------------------------------------
static float getf(const cJSON *o, const char *k, float dflt) {
    const cJSON *f = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsNumber(f) ? (float)f->valuedouble : dflt;
}
static eye_shape_t shape_of(const cJSON *o) {
    const cJSON *f = cJSON_GetObjectItemCaseSensitive(o, "shape");
    const char *s = (cJSON_IsString(f) && f->valuestring) ? f->valuestring : "round";
    if (!strcmp(s, "heart"))    return SHAPE_HEART;
    if (!strcmp(s, "arc_up"))   return SHAPE_ARC_UP;
    if (!strcmp(s, "arc_down")) return SHAPE_ARC_DOWN;
    if (!strcmp(s, "squint"))   return SHAPE_SQUINT;
    return SHAPE_ROUND;
}
static mouth_t mouth_of(const cJSON *o) {
    const cJSON *f = cJSON_GetObjectItemCaseSensitive(o, "mouth");
    const char *s = (cJSON_IsString(f) && f->valuestring) ? f->valuestring : "none";
    if (!strcmp(s, "o"))     return MOUTH_O;
    if (!strcmp(s, "open"))  return MOUTH_OPEN;
    if (!strcmp(s, "smile")) return MOUTH_SMILE;
    return MOUTH_NONE;
}

static bool parse_track(const char *text, anim_track_t *out) {
    cJSON *root = cJSON_Parse(text);
    if (!root) return false;
    out->fps  = (int)getf(root, "fps", 12);
    if (out->fps < 1) out->fps = 12;
    const cJSON *loop = cJSON_GetObjectItemCaseSensitive(root, "loop");
    out->loop = cJSON_IsTrue(loop);
    out->n = 0;
    const cJSON *frames = cJSON_GetObjectItemCaseSensitive(root, "frames");
    const cJSON *fr;
    cJSON_ArrayForEach(fr, frames) {
        if (out->n >= ANIM_MAX_FRAMES) break;
        face_params_t *p = &out->f[out->n++];
        p->openness = getf(fr, "open", 1.0f);
        p->ex = getf(fr, "ex", 0); p->ey = getf(fr, "ey", 0);
        p->scale = getf(fr, "scale", 1.0f);
        p->rot = getf(fr, "rot", 0);
        p->fx = getf(fr, "fx", 0); p->fy = getf(fr, "fy", 0);
        p->shape = shape_of(fr);
        p->mouth = mouth_of(fr);
    }
    cJSON_Delete(root);
    return out->n > 0;
}

// Load a clip from flash into a free cache slot; return it (or NULL).
static const anim_track_t *load_track(const char *name) {
    char path[160];
    snprintf(path, sizeof(path), "%s/%s.json", s_dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { ESP_LOGW(TAG, "missing clip %s", path); return NULL; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 16 * 1024) { fclose(f); return NULL; }
    char *text = malloc(sz + 1);
    if (!text) { fclose(f); return NULL; }
    size_t rd = fread(text, 1, sz, f); fclose(f); text[rd] = '\0';

    int slot = -1;
    for (int i = 0; i < ANIM_CACHE; i++) if (!s_cache[i].used) { slot = i; break; }
    if (slot < 0) slot = 0;   // simple fallback: reuse slot 0 if full

    bool ok = parse_track(text, &s_cache[slot].track);
    free(text);
    if (!ok) { ESP_LOGW(TAG, "parse failed %s", name); return NULL; }

    strncpy(s_cache[slot].name, name, sizeof(s_cache[slot].name) - 1);
    s_cache[slot].name[sizeof(s_cache[slot].name) - 1] = '\0';
    s_cache[slot].used = true;
    ESP_LOGI(TAG, "loaded clip %s (%d frames @ %dfps%s)",
             name, s_cache[slot].track.n, s_cache[slot].track.fps,
             s_cache[slot].track.loop ? ", loop" : "");
    return &s_cache[slot].track;
}

static const anim_track_t *get_track(const char *name) {
    for (int i = 0; i < ANIM_CACHE; i++)
        if (s_cache[i].used && !strcmp(s_cache[i].name, name)) return &s_cache[i].track;
    return load_track(name);
}

static void start_idle(uint32_t now) {
    s_cur = get_track(IDLE_CLIP);
    s_start = now;
    s_has_end = false;
}

void anim_init(const char *clip_dir) {
    strncpy(s_dir, clip_dir, sizeof(s_dir) - 1);
    s_dir[sizeof(s_dir) - 1] = '\0';
    start_idle(app_now_ms());
    if (!s_cur) ESP_LOGE(TAG, "no idle clip at %s/%s.json", s_dir, IDLE_CLIP);
}

uint32_t anim_play(const char *name) {
    const anim_track_t *t = get_track(name);
    if (!t) return 0;   // leave the face on whatever's playing

    uint32_t now = app_now_ms();
    int frame_ms = 1000 / t->fps;
    if (frame_ms < 1) frame_ms = 1;
    uint32_t cycle = (uint32_t)t->n * frame_ms;
    uint32_t active;
    if (t->loop) {
        uint32_t cycles = (MIN_LOOP_MS + cycle - 1) / cycle;   // ceil
        if (cycles < 1) cycles = 1;
        active = cycles * cycle;
    } else {
        active = cycle;
    }
    s_cur = t;
    s_start = now;
    s_end = now + active;
    s_has_end = true;
    return active;
}

void anim_tick(uint32_t now_ms) {
    if (!s_cur) return;

    if (s_has_end && (int32_t)(now_ms - s_end) >= 0) {
        start_idle(now_ms);
        if (!s_cur) return;
    }

    int frame_ms = 1000 / s_cur->fps;
    if (frame_ms < 1) frame_ms = 1;
    uint32_t idx = (now_ms - s_start) / frame_ms;
    if (s_cur->loop) idx %= s_cur->n;
    else if (idx >= (uint32_t)s_cur->n) idx = s_cur->n - 1;

    board_draw_face(&s_cur->f[idx]);
}

void anim_clear_cache(void) {
    for (int i = 0; i < ANIM_CACHE; i++) s_cache[i].used = false;
    s_cur = NULL;
    start_idle(app_now_ms());
}
