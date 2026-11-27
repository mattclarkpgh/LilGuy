// console.c — see console.h.
#include "console.h"
#include "starboy_config.h"
#include "app.h"
#include "brain.h"
#include "personality.h"
#include "speech.h"
#include "settings.h"
#include "board.h"
#include "esp_console.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const char *TAG = "console";

static int cmd_reload(int argc, char **argv) {
    (void)argc; (void)argv;
    esp_err_t err = personality_reload();
    if (err != ESP_OK) { printf("reload failed (0x%x) — kept old personality\n", err); return 1; }
#if STARBOY_ENABLE_SPEECH
    speech_reload_commands();   // re-register MultiNet's list
#endif
    esp_err_t serr = settings_reload();
    if (serr == ESP_OK) board_set_volume(g_settings.audio_volume);
    printf("reloaded: %d commands, settings %s\n",
           personality_count(), serr == ESP_OK ? "applied" : "kept");
    return 0;
}

// Join argv[1..] back into one phrase so "say hello buddy" works.
static int cmd_say(int argc, char **argv) {
    if (argc < 2) { printf("usage: say <phrase>\n"); return 1; }
    char phrase[64] = {0};
    for (int i = 1; i < argc; i++) {
        if (i > 1) strncat(phrase, " ", sizeof(phrase) - strlen(phrase) - 1);
        strncat(phrase, argv[i], sizeof(phrase) - strlen(phrase) - 1);
    }
    int idx = -1;
    for (int i = 0; i < personality_count(); i++)
        if (!strcmp(personality_get(i)->command, phrase)) { idx = i; break; }
    if (idx < 0) { printf("no command '%s'\n", phrase); return 1; }

    event_t tap = { .type = EV_TAP };                 // open the listen window
    event_t cmd = { .type = EV_COMMAND, .arg = idx }; // ...then "hear" it
    app_post_event(&tap);
    app_post_event(&cmd);
    printf("injected '%s' (index %d)\n", phrase, idx);
    return 0;
}

static int cmd_state(int argc, char **argv) {
    (void)argc; (void)argv;
    static const char *moods[] = {"neutral","happy","sleepy","dizzy","hungry","bored"};
    printf("state=%s mood=%s\n", state_name(brain_state()), moods[brain_mood()]);
    return 0;
}

// Live-tweak a setting: 'set sensitivity 0.6', 'set shake_soft 12', 'set volume 90'.
static int cmd_set(int argc, char **argv) {
    if (argc != 3) { printf("usage: set <key> <value>  (see 'settings')\n"); return 1; }
    float v = strtof(argv[2], NULL);
    if (!settings_set(argv[1], v)) { printf("unknown key '%s'\n", argv[1]); return 1; }
    if (!strcmp(argv[1], "volume")) board_set_volume(g_settings.audio_volume);
    printf("set %s = %s (live — edit settings.json to persist)\n", argv[1], argv[2]);
    return 0;
}

static int cmd_settings(int argc, char **argv) {
    (void)argc; (void)argv;
    printf("sensitivity=%.2f shake_soft=%.1f shake_hard=%.1f move=%.1f gyro_move=%.0f flip_z=%.1f\n",
           g_settings.sensitivity, g_settings.shake_soft, g_settings.shake_hard,
           g_settings.move, g_settings.gyro_move, g_settings.flip_z);
    printf("still_before_pickup_ms=%u pickup_cooldown_ms=%u shake_cooldown_ms=%u volume=%d\n",
           (unsigned)g_settings.still_before_pickup_ms, (unsigned)g_settings.pickup_cooldown_ms,
           (unsigned)g_settings.shake_cooldown_ms, g_settings.audio_volume);
    return 0;
}

void console_init(void) {
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    cfg.prompt = "starboy>";
    // USB-Serial-JTAG on this board (USB-C wired to the ESP32-S3 native USB).
    // For a board with a UART bridge instead, swap back to the _uart variant.
    esp_console_dev_usb_serial_jtag_config_t hw = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&hw, &cfg, &repl));

    const esp_console_cmd_t cmds[] = {
        { .command = "reload", .help = "re-read personality.json (no reboot)", .func = cmd_reload },
        { .command = "say",    .help = "say <phrase>: simulate a command",     .func = cmd_say },
        { .command = "state",    .help = "print state + mood",                 .func = cmd_state },
        { .command = "set",      .help = "set <key> <value>: live-tweak a setting", .func = cmd_set },
        { .command = "settings", .help = "print current tunable settings",      .func = cmd_settings },
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++)
        ESP_ERROR_CHECK(esp_console_cmd_register(&cmds[i]));

    ESP_ERROR_CHECK(esp_console_start_repl(repl));
    ESP_LOGI(TAG, "console ready — type 'help'");
}
