// starboy_config.h — build-time feature switches.
#pragma once

// Voice recognition (ESP-SR: AFE + WakeNet + MultiNet).
//   0 = logic-only build: brain + animation + serial console, NO ESP-SR
//       dependency. Flashes clean so you can bring up the board and drive it
//       over the console before the mic/voice work is done. (default)
//   1 = full build: compiles speech.c and calls it. Before setting this, also
//       restore `espressif/esp-sr` in main/idf_component.yml and `esp-sr` in
//       main/CMakeLists.txt REQUIRES, and reconcile the ESP-SR API blocks in
//       speech.c with your installed esp-sr version.
#define STARBOY_ENABLE_SPEECH 0
