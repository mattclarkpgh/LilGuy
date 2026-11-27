Face clips are PARAMETRIC KEYFRAME TRACKS, not bitmaps — one small .json per
clip (a few hundred bytes). The face is drawn procedurally on the AMOLED from
these parameters, so all 17 clips total ~76 KB instead of tens of MB of frames.

Each track: { "fps": N, "loop": bool, "frames": [ {per-frame params}, ... ] }
Per-frame params (see tools/face_render.py for exact meaning):
  open   eye openness 0..1        shape  round|heart|arc_up|arc_down|squint
  ex,ey  eye look offset (px)     scale  overall size
  fx,fy  whole-face shift (px)    rot    whole-face rotation (deg)
  mouth  none|o|open|smile

Regenerate after editing the builders:  python3 tools/make_faces.py
Preview GIFs + the montage are written to previews/ (NOT flashed).

On-device: the animation engine (main/anim.c) already loads these tracks, times
them (one-shot vs looping), keeps the face alive on the idle loop, and calls
board_draw_face(face_params) once per frame. The ONLY thing left to implement is
board_draw_face() in board.c — port tools/face_render.py::render_frame() to the
SH8601 panel, using the FACE_* geometry constants in main/anim.h so it matches
the previews.
