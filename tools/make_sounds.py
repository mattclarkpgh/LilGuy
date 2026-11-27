"""Generate baby-talk sound clips to data/sounds/<name>.wav.

Procedural blips/chirps/whines — mono 16-bit (the format the ES8311 plays).
Sample rate 22.05 kHz. Short and "vocal" (a couple of harmonics + vibrato) so
they read as a little creature, not a smoke alarm. Edit the recipes below and
re-run; swap in real recordings later if you like.

Run:  python3 tools/make_sounds.py
"""
import os, wave, struct
import numpy as np

SR = 22050
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), "data", "sounds")
os.makedirs(OUT, exist_ok=True)


def tone(freqs, dur, amp=0.6, vib=0.0, vib_hz=14, harm=(1.0, 0.25, 0.12)):
    """A pitched blip. freqs = (start,end) or a single value; glides between.
    harm = relative amplitudes of harmonics 1,2,3 (gives a vocal timbre)."""
    n = int(SR * dur)
    t = np.linspace(0, dur, n, endpoint=False)
    if np.isscalar(freqs):
        f = np.full(n, float(freqs))
    else:
        f = np.linspace(freqs[0], freqs[1], n)
    if vib:
        f = f * (1.0 + vib * np.sin(2 * np.pi * vib_hz * t))
    phase = np.cumsum(2 * np.pi * f / SR)
    sig = np.zeros(n)
    for k, a in enumerate(harm, start=1):
        sig += a * np.sin(k * phase)
    return sig * amp


def noise(dur, amp=0.5, lp=0.3):
    n = int(SR * dur)
    x = np.random.uniform(-1, 1, n)
    # cheap one-pole lowpass for a breathy, non-hissy texture
    y = np.zeros(n)
    for i in range(1, n):
        y[i] = lp * x[i] + (1 - lp) * y[i - 1]
    return y * amp


def silence(dur):
    return np.zeros(int(SR * dur))


def env(sig, a=0.01, r=0.04):
    """Attack/release fade to kill clicks."""
    n = len(sig)
    e = np.ones(n)
    na, nr = int(SR * a), int(SR * r)
    if na: e[:na] = np.linspace(0, 1, na)
    if nr: e[-nr:] = np.linspace(1, 0, nr)
    return sig * e


def seq(*parts):
    return np.concatenate(parts)


# --- the baby-talk vocabulary ----------------------------------------------
def build():
    s = {}
    s["chirp_happy"]   = seq(env(tone((700, 1000), 0.10)), silence(0.02), env(tone((1000, 1300), 0.10)))
    s["trill_happy"]   = env(tone((900, 1250), 0.42, vib=0.06))
    s["beat_loop"]     = seq(*[seq(env(tone(640, 0.09)), silence(0.21)) for _ in range(4)])
    s["whirr"]         = seq(env(tone((400, 1400), 0.3)), env(tone((1400, 400), 0.3)))
    s["smooch"]        = env(noise(0.08, amp=0.4, lp=0.5) + tone((500, 220), 0.08, amp=0.5), a=0.005, r=0.03)
    s["whine_hungry"]  = env(tone((1100, 520), 0.5, vib=0.10, vib_hz=11))
    s["sigh_soft"]     = env(noise(0.5, amp=0.35, lp=0.15) + tone((320, 240), 0.5, amp=0.12), a=0.05, r=0.2)
    s["trill_bright"]  = seq(*[env(tone(f, 0.09)) for f in (700, 900, 1100, 1350)])
    s["chirp_curious"] = seq(env(tone(750, 0.10)), silence(0.02), env(tone((850, 1250), 0.14)))
    s["whine_low"]     = env(tone((460, 360), 0.26, vib=0.05))
    s["chirp_call"]    = seq(*[seq(env(tone(1000, 0.10, amp=0.7)), silence(0.07)) for _ in range(3)])
    s["giggle"]        = seq(*[seq(env(tone(1150 + (i % 2) * 180, 0.06)), silence(0.05)) for i in range(5)])
    s["woozy"]         = env(tone(320, 0.7, vib=0.08, vib_hz=5) + tone(338, 0.7, amp=0.4), a=0.05, r=0.2)
    s["yelp"]          = seq(env(tone((900, 1450), 0.07)), env(tone((1450, 950), 0.07)))
    return s


def write_wav(path, sig):
    sig = np.clip(sig, -1, 1)
    pcm = (sig * 32767).astype(np.int16)
    with wave.open(path, "w") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())


def main():
    for name, sig in build().items():
        p = os.path.join(OUT, f"{name}.wav")
        write_wav(p, sig)
        print(f"  {name:14s} {len(sig)/SR:4.2f}s")


if __name__ == "__main__":
    main()
