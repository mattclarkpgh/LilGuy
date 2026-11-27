// board.h — hardware abstraction for the Waveshare ESP32-S3-Touch-AMOLED-1.8.
//
// THIS IS THE GRAFT POINT. Every function here is a stub in board.c. Fill each
// one in from Waveshare's demo/BSP for this board (display SH8601 over QSPI,
// ES8311 codec mic+speaker over I2S, QMI8658 IMU, FT3168 touch, PCF85063 RTC,
// AXP2101 PMIC). The rest of the firmware only ever calls these — so you can
// get the brain + voice logic running against stubs, then light up real
// hardware one function at a time.
#pragma once
#include "state.h"
#include "app.h"
#include "anim.h"      // face_params_t + FACE_* geometry
#include "esp_err.h"
#include <stddef.h>
#include <stdbool.h>

esp_err_t board_init(void);

// --- Display ---------------------------------------------------------------
// Draw ONE fully-resolved face frame to the AMOLED and flush. This is the only
// pixel-pushing the engine needs from you: render two glowing eyes (+ optional
// mouth) from the params, using the FACE_* geometry in anim.h so it matches the
// GIF previews. Called by anim_tick() every frame; keep it quick.
// Port tools/face_render.py::render_frame() here.
void board_draw_face(const face_params_t *p);

void board_set_eyes_attentive(void);   // "I'm listening" accent (optional)
void board_set_eyes_neutral(void);
void board_set_brightness_low(void);   // battery-saver / sleepy dim

// --- Audio -----------------------------------------------------------------
// Play a baby-talk sound clip by name (non-blocking).
void board_play_sound(const char *clip);
// Set speaker output volume (0..100); used on settings reload.
void board_set_volume(int vol);
// Pull up to max_samples of 16 kHz / 16-bit / mono mic audio for the AFE.
// Return the number of samples written. Return 0 if none available.
size_t board_mic_read(int16_t *buf, size_t max_samples);

// --- Haptics ---------------------------------------------------------------
void board_haptic(haptic_t pattern);

// --- Sensors ---------------------------------------------------------------
// Poll for one pending input event (IMU gesture, touch, PMIC). Return true and
// fill *out if there is one; false if nothing happened. Called every tick.
bool board_poll_event(event_t *out);

// --- Environment -----------------------------------------------------------
bool board_is_night(void);     // from the RTC (PCF85063)
bool board_battery_low(void);  // from the PMIC (AXP2101)
