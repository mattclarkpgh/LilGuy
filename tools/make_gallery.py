"""Explore the expressive range of the parametric face format.

Generates a broad set of example clips using ONLY the current parameters
(open, ex, ey, scale, rot, fx, fy, shape, mouth) to show what the format can
express beyond a plain stare. Outputs GIFs to previews/gallery/ and a labeled
montage. These are illustrative — not device clips.

Run:  python3 tools/make_gallery.py
"""
import os, math
from PIL import Image, ImageDraw, ImageFont
import face_render as fr

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "previews", "gallery")
os.makedirs(OUT, exist_ok=True)
PW, PH = 184, 224

def T(i, n): return i / max(1, n - 1)
def F(**kw): return kw   # one frame

# ---- example clips: (fps, loop, [frames]) ----
def curious_tilt():       # head-tilt + eyes up = "hmm?"
    n = 14
    return 14, False, [F(rot=18*math.sin(math.pi*T(i,n)), ey=-8, scale=1.05) for i in range(n)]

def suspicious():         # side-eye squint
    return 12, False, [F(ex=28, open=0.6, shape="squint") for _ in range(12)]

def excited_bounce():
    n = 16
    return 18, True, [F(fy=-32*abs(math.sin(2*math.pi*T(i,n))), scale=1.1, shape="arc_up") for i in range(n)]

def sad_droop():
    n = 14
    return 12, False, [F(shape="arc_down", ey=12*T(i,n), open=1-0.3*T(i,n), scale=0.95) for i in range(n)]

def sleepy_drift():
    n = 16
    return 12, False, [F(open=1-0.8*T(i,n), ey=8*T(i,n)) for i in range(n)]

def love_pulse():
    n = 14
    return 14, True, [F(shape="heart", scale=1+0.14*math.sin(2*math.pi*T(i,n))) for i in range(n)]

def angry_tremble():
    n = 16
    return 20, True, [F(shape="squint", scale=1.12, open=0.7,
                        fx=4*math.sin(8*math.pi*T(i,n)), rot=3*math.sin(8*math.pi*T(i,n))) for i in range(n)]

def surprise_pop():
    seq = [1.0, 1.25, 1.42, 1.4, 1.3, 1.2, 1.12]
    return 16, False, [F(scale=s, open=1.15, mouth="o") for s in seq]

def laugh():
    n = 16
    return 18, True, [F(shape="arc_up", fy=-8*abs(math.sin(4*math.pi*T(i,n))), mouth="smile") for i in range(n)]

def scan_search():
    n = 24
    return 12, True, [F(ex=32*math.sin(2*math.pi*T(i,n))) for i in range(n)]

def dizzy_spin():
    n = 20
    f = []
    for i in range(n):
        a = 2*math.pi*T(i,n)
        f.append(F(ex=16*math.cos(a), ey=16*math.sin(a), rot=10*math.sin(a), open=0.9))
    return 16, True, f

def nod_yes():
    n = 18
    return 16, False, [F(fy=18*abs(math.sin(2*math.pi*T(i,n)))) for i in range(n)]

def shake_no():
    n = 18
    return 16, False, [F(fx=18*math.sin(2*math.pi*T(i,n))) for i in range(n)]

def shy_peek():
    n = 16
    return 14, False, [F(ey=44*(1-T(i,n)), scale=0.85+0.15*T(i,n), open=0.8) for i in range(n)]

def content_smile():
    n = 16
    return 12, True, [F(shape="arc_up", mouth="smile", ey=3*math.sin(2*math.pi*T(i,n))) for i in range(n)]

def bored_sway():
    n = 20
    return 10, True, [F(open=0.55, fx=10*math.sin(2*math.pi*T(i,n)), shape="arc_down") for i in range(n)]

def sneeze():
    # scrunch -> burst -> settle
    f = []
    for i in range(6):   # build
        t = T(i,6); f.append(F(shape="squint", open=0.5-0.3*t, scale=0.92, fy=3*t))
    f += [F(scale=1.35, open=1.3, mouth="o", fx=12), F(scale=1.35, open=1.3, mouth="o", fx=-10)]  # ACHOO
    for i in range(5):   # settle
        t = T(i,5); f.append(F(scale=1.0, open=1-0.1*(1-t)))
    return 16, False, f

def zoom_lean_in():
    n = 12
    return 14, False, [F(scale=1+0.55*T(i,n), ey=4*T(i,n)) for i in range(n)]

def spin():
    n = 16
    return 18, False, [F(rot=360*T(i,n)) for i in range(n)]

def wink_attempt():
    # both eyes move together -> this reads as a BLINK, not a wink.
    seq = [1, 1, 0.3, 0.0, 0.3, 1, 1]
    return 16, False, [F(open=o) for o in seq]

CLIPS = {
    "curious_tilt": curious_tilt, "suspicious": suspicious, "excited_bounce": excited_bounce,
    "sad_droop": sad_droop, "sleepy_drift": sleepy_drift, "love_pulse": love_pulse,
    "angry_tremble": angry_tremble, "surprise_pop": surprise_pop, "laugh": laugh,
    "scan_search": scan_search, "dizzy_spin": dizzy_spin, "nod_yes": nod_yes,
    "shake_no": shake_no, "shy_peek": shy_peek, "content_smile": content_smile,
    "bored_sway": bored_sway, "sneeze": sneeze, "zoom_lean_in": zoom_lean_in,
    "spin": spin, "wink_attempt(=blink)": wink_attempt,
}

def main():
    reps = []
    for name, build in CLIPS.items():
        fps, loop, frames = build()
        imgs = [fr.render_frame({**fr.DEFAULT, **p}).resize((PW, PH), Image.LANCZOS) for p in frames]
        safe = name.replace("(", "_").replace(")", "").replace("=", "")
        imgs[0].save(os.path.join(OUT, f"{safe}.gif"), save_all=True, append_images=imgs[1:],
                     duration=int(1000/fps), loop=0 if loop else 1, disposal=2)
        reps.append((name, imgs[len(imgs)//2]))
        print(f"  {name:22s} {len(frames):2d}f @ {fps}fps {'loop' if loop else 'once'}")

    cols = 5
    rows = math.ceil(len(reps)/cols)
    pad, lh = 8, 18
    cw, ch = PW//2, PH//2
    m = Image.new("RGB", (cols*(cw+pad)+pad, rows*(ch+lh+pad)+pad), (16, 18, 26))
    d = ImageDraw.Draw(m)
    try: font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 11)
    except Exception: font = ImageFont.load_default()
    for i, (name, img) in enumerate(reps):
        r, c = divmod(i, cols)
        x, y = pad+c*(cw+pad), pad+r*(ch+lh+pad)
        m.paste(img.resize((cw, ch), Image.LANCZOS), (x, y))
        d.text((x+2, y+ch+2), name, fill=(190, 205, 220), font=font)
    out = os.path.join(ROOT, "previews", "gallery_montage.png")
    m.save(out)
    print("montage:", out)

if __name__ == "__main__":
    main()
