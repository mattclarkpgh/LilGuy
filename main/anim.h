// anim.h — the face animation engine.
//
// Clips are parametric keyframe tracks in /data/clips/<name>.json (see
// tools/face_render.py for the authoring side). This engine loads + caches
// them, keeps the face alive on an idle loop, plays a named clip for a sensible
// duration, and each tick hands the resolved per-frame parameters to
// board_draw_face() — the one low-level "draw two glowing eyes" routine you
// implement for the AMOLED.
//
// Geometry below matches face_render.py exactly, so your C draw lines up with
// the GIF previews. Canvas is the panel: 368 x 448 portrait.
#pragma once
#include "state.h"
#include <stdbool.h>

#define FACE_W       368
#define FACE_H       448
#define FACE_EYE_DX  69    // eye spacing from center, px  (W * 0.19)
#define FACE_EYE_Y   206   // eye row, px                  (H * 0.46)
#define FACE_EYE_R   49    // base eye radius, px          (W * 0.135)

typedef enum { SHAPE_ROUND, SHAPE_HEART, SHAPE_ARC_UP, SHAPE_ARC_DOWN, SHAPE_SQUINT } eye_shape_t;
typedef enum { MOUTH_NONE, MOUTH_O, MOUTH_OPEN, MOUTH_SMILE } mouth_t;

// One fully-resolved frame — exactly what board_draw_face() renders.
typedef struct {
    float       openness;   // eye vertical scale, 0..~1.2
    float       ex, ey;     // eye look offset (px)
    float       scale;      // overall size multiplier
    float       rot;        // whole-face rotation (deg, about the eye row)
    float       fx, fy;     // whole-face translate (px)
    eye_shape_t shape;
    mouth_t     mouth;
} face_params_t;

// Set the clip directory (e.g. "/data/clips") and start the idle loop.
void anim_init(const char *clip_dir);

// Start a clip by name. Returns how long the brain should hold the reaction
// (ms): a one-shot clip's length, or enough whole loops of a looping clip to
// cover a minimum. Returns 0 if the clip can't be loaded (face stays on idle).
uint32_t anim_play(const char *name);

// Advance the active clip and draw the current frame. Call every main tick.
// When a played clip finishes it auto-returns to the idle loop.
void anim_tick(uint32_t now_ms);

// Drop cached tracks (e.g. after you push new clip JSON and want them re-read).
void anim_clear_cache(void);
