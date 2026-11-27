Baby-talk sound clips — mono 16-bit WAV at 22.05 kHz (what the ES8311 plays).
Generated procedurally; edit the recipes and re-run, or drop in real recordings
with the same names.

Regenerate:  python3 tools/make_sounds.py

On-device TODO: board_play_sound(name) plays data/sounds/<name>.wav through the
ES8311 DAC (strip the 44-byte WAV header or parse it; the rest is raw PCM).
