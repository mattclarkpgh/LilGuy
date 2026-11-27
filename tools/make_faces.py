"""Generate face clips: writes compact keyframe tracks to data/clips/<name>.json
(these are what the firmware flashes + plays), GIF previews to previews/clips/,
and a labeled montage so you can eyeball the whole set at once.

Run:  python3 tools/make_faces.py
"""
import json, os, math
from PIL import Image, ImageDraw, ImageFont
import face_render as fr

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CLIP_DIR = os.path.join(ROOT, "data", "clips")
PREV_DIR = os.path.join(ROOT, "previews", "clips")
os.makedirs(CLIP_DIR, exist_ok=True)
os.makedirs(PREV_DIR, exist_ok=True)

PREV_W, PREV_H = 184, 224   # half-size previews (tracks are resolution-free)


def roundf(v):
    return round(v, 2) if isinstance(v, float) else v


def resolve(frames):
    """Fill defaults + round, so the stored track is complete and compact."""
    out = []
    for p in frames:
        q = {**fr.DEFAULT, **p}
        out.append({k: roundf(v) for k, v in q.items()})
    return out


def main():
    reps = []
    for name, builder in fr.CLIPS.items():
        fps, loop, frames = builder()
        track = {"fps": fps, "loop": loop, "frames": resolve(frames)}
        with open(os.path.join(CLIP_DIR, f"{name}.json"), "w") as f:
            json.dump(track, f, separators=(",", ":"))

        imgs = [fr.render_frame(p).resize((PREV_W, PREV_H), Image.LANCZOS) for p in frames]
        imgs[0].save(os.path.join(PREV_DIR, f"{name}.gif"), save_all=True,
                     append_images=imgs[1:], duration=int(1000 / fps),
                     loop=0 if loop else 1, disposal=2)
        reps.append((name, imgs[len(imgs) // 2]))
        print(f"  {name:11s} {len(frames):2d} frames @ {fps}fps "
              f"{'loop' if loop else 'once'}")

    # montage grid
    cols = 6
    rows = math.ceil(len(reps) / cols)
    pad, label_h = 8, 18
    cw, ch = PREV_W // 2, PREV_H // 2
    mont = Image.new("RGB", (cols * (cw + pad) + pad, rows * (ch + label_h + pad) + pad), (18, 20, 28))
    d = ImageDraw.Draw(mont)
    try:
        font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 12)
    except Exception:
        font = ImageFont.load_default()
    for i, (name, img) in enumerate(reps):
        r, c = divmod(i, cols)
        x = pad + c * (cw + pad)
        y = pad + r * (ch + label_h + pad)
        mont.paste(img.resize((cw, ch), Image.LANCZOS), (x, y))
        d.text((x + 2, y + ch + 2), name, fill=(200, 210, 220), font=font)
    out = os.path.join(ROOT, "previews", "faces_montage.png")
    mont.save(out)
    print("montage:", out)


if __name__ == "__main__":
    main()
