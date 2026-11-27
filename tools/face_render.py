"""face_render.py — reference renderer + clip definitions for the Starboy face.

The on-device face is drawn PROCEDURALLY, not from stored bitmaps: each "clip"
is a short list of per-frame parameters (eye openness, position, shape, a whole-
face translate/scale/rotate, optional mouth). That keeps every animation a few
hundred bytes of JSON instead of megabytes of frames — fast to play, trivial to
edit, and it fits the tiny flash.

This module is the SOURCE OF TRUTH for what each parameter means. Port
render_frame() into board_play_face()/board_anim_tick() on the ESP32 (draw the
same glowing ovals to the AMOLED) and the stored tracks will look identical to
the GIF previews.

Face canvas matches the panel: 368 x 448 (portrait AMOLED). Background is near-
black so AMOLED pixels switch off (true black + power saving); eyes are a soft
cyan-white glow.
"""
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

W, H = 368, 448
BG         = np.array([6, 10, 18], dtype=np.float32)      # near-black navy
CORE_COLOR = np.array([170, 235, 255], dtype=np.float32)  # bright eye core
GLOW_COLOR = np.array([40, 130, 190], dtype=np.float32)   # soft halo
GLOW_GAIN  = 1.1

EYE_DX = int(W * 0.19)     # horizontal eye spacing from center
EYE_Y  = int(H * 0.46)     # eye row
EYE_R  = int(W * 0.135)    # base eye radius

DEFAULT = dict(open=1.0, ex=0.0, ey=0.0, scale=1.0, rot=0.0,
               fx=0.0, fy=0.0, shape="round", mouth="none")


def _heart(draw, cx, cy, s, fill):
    r = s * 0.5
    draw.ellipse([cx - s, cy - r, cx, cy + r * 0.2], fill=fill)
    draw.ellipse([cx, cy - r, cx + s, cy + r * 0.2], fill=fill)
    draw.polygon([(cx - s, cy), (cx + s, cy), (cx, cy + s)], fill=fill)


def _eye(draw, cx, cy, rx, ry, shape):
    if shape == "heart":
        _heart(draw, cx, cy, rx, 255)
    elif shape in ("arc_up", "arc_down"):
        # happy (^) or sad (v) arc, drawn as a thick stroke
        w = int(rx * 0.5)
        if shape == "arc_up":
            draw.arc([cx - rx, cy - ry, cx + rx, cy + ry * 2], 180, 360, fill=255, width=w)
        else:
            draw.arc([cx - rx, cy - ry * 2, cx + rx, cy + ry], 0, 180, fill=255, width=w)
    elif shape == "squint":
        draw.ellipse([cx - rx, cy - ry * 0.35, cx + rx, cy + ry * 0.35], fill=255)
    else:  # round
        draw.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=255)


def render_frame(p, w=W, h=H):
    """Render one frame of parameters to an RGB PIL image."""
    q = {**DEFAULT, **p}
    ink = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(ink)

    cx = w / 2
    for sign in (-1, 1):
        ex = cx + sign * EYE_DX + q["fx"] + q["ex"]
        ey = EYE_Y + q["fy"] + q["ey"]
        rx = EYE_R * q["scale"]
        ry = EYE_R * q["scale"] * max(0.04, q["open"])
        _eye(d, ex, ey, rx, ry, q["shape"])

    if q["mouth"] == "o":
        d.ellipse([cx - 26, h * 0.62 - 30, cx + 26, h * 0.62 + 30], fill=255)
    elif q["mouth"] == "open":
        d.ellipse([cx - 34, h * 0.62 - 18, cx + 34, h * 0.62 + 18], fill=255)
    elif q["mouth"] == "smile":
        d.arc([cx - 40, h * 0.60 - 40, cx + 40, h * 0.60 + 40], 20, 160, fill=255, width=10)

    if q["rot"]:
        ink = ink.rotate(q["rot"], center=(cx, EYE_Y), resample=Image.BILINEAR)

    core = np.asarray(ink, dtype=np.float32) / 255.0
    glow = np.asarray(ink.filter(ImageFilter.GaussianBlur(20)), dtype=np.float32) / 255.0

    out = (BG[None, None, :]
           + glow[..., None] * GLOW_COLOR[None, None, :] * GLOW_GAIN
           + core[..., None] * CORE_COLOR[None, None, :])
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGB")


# --- clip builders: each returns (fps, loop, [frame params ...]) ------------
def _t(i, n):
    return i / max(1, n - 1)

def idle():
    f = [dict(ey=3 * math.sin(2 * math.pi * _t(i, 24))) for i in range(24)]
    return 12, True, f

def blink():
    seq = [1, 1, 0.6, 0.15, 0.0, 0.15, 0.6, 1]
    return 18, False, [dict(open=o) for o in seq]

def wiggle():
    n = 14
    return 16, False, [dict(fx=18 * math.sin(2 * math.pi * _t(i, n)),
                            rot=6 * math.sin(2 * math.pi * _t(i, n))) for i in range(n)]

def bounce():
    n = 14
    return 16, False, [dict(fy=-34 * abs(math.sin(math.pi * _t(i, n)))) for i in range(n)]

def dance():
    n = 20
    f = []
    for i in range(n):
        t = _t(i, n)
        f.append(dict(fx=22 * math.sin(2 * math.pi * t),
                      fy=-16 * abs(math.sin(2 * math.pi * t)),
                      rot=8 * math.sin(4 * math.pi * t)))
    return 16, True, f

def spin():
    n = 16
    return 18, False, [dict(rot=360 * _t(i, n)) for i in range(n)]

def heart_eyes():
    n = 14
    return 14, False, [dict(shape="heart", scale=1.0 + 0.12 * math.sin(2 * math.pi * _t(i, n))) for i in range(n)]

def beg():
    n = 14
    return 14, False, [dict(scale=1.18, ey=-12, open=1.0,
                            fx=4 * math.sin(4 * math.pi * _t(i, n))) for i in range(n)]

def yawn():
    n = 16
    f = []
    for i in range(n):
        t = _t(i, n)
        bump = math.sin(math.pi * t)            # 0->1->0
        f.append(dict(open=1.0 - 0.8 * bump, shape="squint" if bump > 0.5 else "round",
                      mouth="o" if bump > 0.3 else "none"))
    return 12, False, f

def stretch():
    n = 14
    return 14, False, [dict(scale=1.0 + 0.28 * math.sin(math.pi * _t(i, n)), open=1.1) for i in range(n)]

def sheepish():
    n = 14
    return 12, False, [dict(ex=26, open=0.6, shape="arc_down") for _ in range(n)]

def lean_in():
    n = 12
    return 14, False, [dict(scale=1.0 + 0.5 * _t(i, n), ey=4 * _t(i, n)) for i in range(n)]

def sigh():
    n = 14
    f = []
    for i in range(n):
        t = _t(i, n)
        f.append(dict(open=1.0 - 0.55 * t, ey=8 * t, shape="arc_down" if t > 0.6 else "round"))
    return 12, False, f

def lookabout():
    n = 24
    return 12, False, [dict(ex=30 * math.sin(2 * math.pi * _t(i, n))) for i in range(n)]

def giggle():
    n = 14
    return 16, False, [dict(shape="arc_up", fx=6 * math.sin(6 * math.pi * _t(i, n)),
                            fy=-6 * abs(math.sin(4 * math.pi * _t(i, n)))) for i in range(n)]

def dizzy():
    n = 20
    f = []
    for i in range(n):
        a = 2 * math.pi * _t(i, n)
        f.append(dict(ex=16 * math.cos(a), ey=16 * math.sin(a), rot=10 * math.sin(a), open=0.9))
    return 16, True, f

def surprise():
    seq = [1.0, 1.25, 1.4, 1.4, 1.3, 1.2]
    return 14, False, [dict(scale=s, open=1.15, mouth="o") for s in seq]

# Map clip name -> builder. Names must match personality.json.
CLIPS = {
    "idle": idle, "blink": blink, "wiggle": wiggle, "bounce": bounce,
    "dance": dance, "spin": spin, "heart_eyes": heart_eyes, "beg": beg,
    "yawn": yawn, "stretch": stretch, "sheepish": sheepish, "lean_in": lean_in,
    "sigh": sigh, "lookabout": lookabout, "giggle": giggle, "dizzy": dizzy,
    "surprise": surprise,
}
