// console.h — a tiny serial REPL for tinkering while it's on your desk.
//   reload            re-read personality.json + settings.json (no reboot)
//   say <phrase>      simulate hearing a command (opens the listen window first)
//   state             print current state + mood
//   set <key> <val>   live-tweak a setting (sensitivity, shake_soft, volume, ...)
//   settings          print the current tunable settings
#pragma once
void console_init(void);
