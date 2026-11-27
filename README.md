# LilGuy

A DIY **offline digital pet** — an expressive glowing-eyed face on a tiny AMOLED
that reacts to being picked up, shaken and flipped, chirps back in baby-talk,
and (optionally) responds to spoken commands. No WiFi, no cloud, no LLM —
everything runs on one ESP32-S3.

![The face in many moods](previews/gallery_montage.png)

A little brain decides how he feels; a procedural face shows it; sounds and a
haptic buzz punctuate it. His personality and the feel of his senses live in
plain JSON on the device that you can tweak **live over a serial cable — no
rebuild**.

```
pickup / shake / flip ─┐
spoken command ────────┤──► BRAIN ──► face animation + baby-talk sound + buzz
(idle: blinks, bored   │
 sighs, night sleep) ──┘
```

## Hardware

- **Waveshare ESP32-S3-Touch-AMOLED-1.8** — ESP32-S3R8 (8 MB PSRAM, 16 MB
  flash), 1.8″ AMOLED 368×448, ES8311 mic + speaker, QMI8658 IMU, capacitive
  touch, PCF85063 RTC, AXP2101 PMIC, LiPo battery. *(This board ships in two
  variants — SH8601/FT3168 and CO5300/CST816S — the BSP handles both
  transparently.)*
- Optional: a small haptic vibration motor.

## Status

| ✅ Working | 🔌 Stub / optional |
|---|---|
| **Display** — glowing-eye face on the AMOLED (LVGL v9 via the board BSP) | **Voice commands** — ESP-SR wiring is in `speech.c` but **off by default** (`STARBOY_ENABLE_SPEECH 0`) |
| **Audio** — baby-talk WAV playback through the ES8311 codec | **Mic read** (`board_mic_read`) — needed only for voice |
| **IMU gestures** — pickup / soft+hard shake / flip → reactions (QMI8658) | **Night sleep** (`board_is_night`) — PCF85063 RTC |
| **Brain** — states, moods, idle interjections, reaction priority | **Battery** (`board_battery_low`) — AXP2101 PMIC |
| **Personality + tuning** — editable JSON, live `reload` / `set` | **Haptic motor** (`board_haptic`) — currently logs only |
| **Serial console** — `reload` / `say` / `state` / `set` / `settings` | **Touch** — controller is up (BSP); gestures not yet wired |

Out of the box it boots to an idling, blinking face that reacts to how you
handle it and chirps back. Voice and the remaining sensors are additive from
there.

## The face

Each expression is a **parametric keyframe track** — a small JSON file of
per-frame numbers (eye openness, position, scale, rotation, whole-face shift,
shape, mouth) that the firmware draws procedurally as two glowing eyes. All 17
default clips total ~76 KB; there are no stored bitmaps.

Author them in the **visual editor** (live preview, timeline, sliders, import/
export, reference-sketch tracing):

- Hosted: https://claude.ai/artifact/D5cBJuZ9UW5c8cCxnqtrcn
- Source: [`tools/face_editor.html`](tools/face_editor.html) (works offline too)

`tools/face_render.py` is the reference renderer (and the spec for the on-device
draw). `tools/make_faces.py`, `make_sounds.py` and `make_gallery.py` regenerate
the clips, sounds and preview galleries.

## Quick start (build & flash)

> 🪟 **On Windows?** See **[WINDOWS-SETUP.md](WINDOWS-SETUP.md)** for a complete,
> beginner-friendly step-by-step (toolkit install, finding the COM port, the
> flash/power-cycle quirks, and the animation iteration loop).

Requires **ESP-IDF 5.5+** (the display BSP needs it). If you're on an older IDF:

```bash
cd ~/esp/esp-idf && git fetch && git checkout v5.5.1 \
  && git submodule update --init --recursive \
  && ./install.sh esp32s3 && . ./export.sh
```

Then, from this repo:

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

Notes:
- The USB-C port is the ESP32-S3's **native USB** → `/dev/ttyACM0` (Linux),
  `/dev/cu.usbmodem*` (macOS), `COMx` (Windows). Logs **and** the interactive
  console share this one cable.
- **Power-cycle the board after flashing** — the AMOLED doesn't re-init over the
  flash tool's warm reset, so you'll get a blank screen until you unplug/replug.
- If flashing can't connect, hold **BOOT**, tap **PWR** to power on, release
  BOOT, flash, then power-cycle. Close any open monitor first (a busy port
  fails).
- `data/` is baked into the `storage` LittleFS partition and flashed with the
  app automatically.

## Tuning & personality — live, no rebuild

Two JSON files on the device drive behavior, and the serial console lets you
change them without reflashing:

- **`data/personality.json`** — `commands[]` (what you say → face/sound/buzz/
  next-state) and `environment{}` (self-initiated reactions: blink, bored,
  lonely, sleep, wake, pickup, giggle, dizzy, flip, hungry).
- **`data/settings.json`** — IMU gesture thresholds + speaker volume. The master
  knob is **`sensitivity`** (higher = triggers more easily).

Console commands (`starboy>` prompt over the serial monitor):

| command | does |
|---|---|
| `settings` | print the current tunables |
| `set sensitivity 0.6` | live-tweak any knob (`set shake_soft 12`, `set volume 90`, …) |
| `say hello buddy` | fire a command as if heard (opens the listen window first) |
| `reload` | re-read `personality.json` + `settings.json` from flash |
| `state` | print current state + mood |

Typical loop: handle him while watching the `imu:` log lines, `set sensitivity`
until gestures trigger right, then write the good values into
`data/settings.json` so they persist.

## Enabling voice (optional)

1. Set `STARBOY_ENABLE_SPEECH 1` in `main/starboy_config.h`.
2. Restore `espressif/esp-sr` in `main/idf_component.yml` and `esp-sr` in
   `main/CMakeLists.txt` `REQUIRES`.
3. Uncomment the model picks in `sdkconfig.defaults`, reconcile the three marked
   ESP-SR blocks in `speech.c` with your esp-sr version, and implement
   `board_mic_read` (I²S from the ES8311, 16 kHz/16-bit/mono).

Default trigger is **gesture-gated** (pickup/tap opens a ~3 s listen window) — no
always-on wake word. A custom "hey buddy" needs Espressif's TTS-sample training
or the open-source microWakeWord path.

## Project layout

```
main/
  app_main.c       boot, main loop, event queue
  brain.c/.h       behavior state machine (moods, idle, reactions, priority)
  anim.c/.h        animation engine (loads tracks, times clips, drives draws)
  board.c/.h       hardware: display (LVGL), audio (ES8311), IMU (QMI8658)
  personality.c    personality.json loader + live reload
  settings.c       settings.json loader + live `set`
  speech.c         ESP-SR glue (voice; compiled out by default)
  console.c        serial REPL
  state.c/.h       shared enums + string helpers
  starboy_config.h build switches (voice on/off)
data/
  personality.json, settings.json
  clips/*.json     face animation tracks
  sounds/*.wav     baby-talk audio
tools/
  face_editor.html visual keyframe editor
  face_render.py   reference renderer (spec for the on-device draw)
  make_*.py        regenerate clips / sounds / galleries
previews/          rendered GIFs + montages (not flashed)
```

## Roadmap

- Wire the remaining sensors: RTC night-sleep, PMIC battery "hungry", touch.
- A gesture-opened **on-device settings screen** (tune sensitivity by touch).
- Optional **raster clip pipeline** for hand-drawn frames (vs. the parametric
  eyes), and an **extended face format** (eyebrows, per-eye winks, mood color,
  floating symbols).
- Haptic motor driver.

## Notes

Inspired by [hesjustalittleguy.com](https://hesjustalittleguy.com/). Internal
module/prefix name is `starboy` (the project's original codename); the device
and repo are "LilGuy." Firmware is C on ESP-IDF; the editor and asset tools are
browser/Python.
