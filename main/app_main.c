// app_main.c — boot, wire the pieces together, run the main loop.
//
// Flow each tick (~20 ms): drain sensor events + recognized commands into the
// brain, then let the brain advance time and animation.
#include "app.h"
#include "board.h"
#include "brain.h"
#include "personality.h"
#include "anim.h"
#include "speech.h"
#include "console.h"
#include "settings.h"
#include "starboy_config.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "esp_littlefs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

static const char *TAG = "app";
static QueueHandle_t s_evq;

bool app_post_event(const event_t *ev) {
    if (!s_evq) return false;
    return xQueueSend(s_evq, ev, 0) == pdTRUE;
}

uint32_t app_now_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void mount_fs(void) {
    esp_vfs_littlefs_conf_t conf = {
        .base_path = "/data",
        .partition_label = "storage",
        .format_if_mount_failed = true,
        .dont_mount = false,
    };
    ESP_ERROR_CHECK(esp_vfs_littlefs_register(&conf));
    ESP_LOGI(TAG, "LittleFS mounted at /data");
}

void app_main(void) {
    ESP_ERROR_CHECK(nvs_flash_init());
    mount_fs();

    s_evq = xQueueCreate(16, sizeof(event_t));

    settings_load("/data/settings.json");   // tunables (volume + IMU); defaults if absent

    ESP_ERROR_CHECK(board_init());

    if (personality_load("/data/personality.json") != ESP_OK)
        ESP_LOGE(TAG, "personality load failed — check /data/personality.json");

    anim_init("/data/clips");   // loads the idle loop; keeps the face alive

    uint32_t now = app_now_ms();
    brain_init(now);
#if STARBOY_ENABLE_SPEECH
    ESP_ERROR_CHECK(speech_init());
#endif
    console_init();

    ESP_LOGI(TAG, "starboy up: %d commands", personality_count());

    event_t ev;
    while (1) {
        now = app_now_ms();

        // 1) hardware events (gestures, touch, battery)
        while (board_poll_event(&ev)) app_post_event(&ev);

        // 2) recognized voice commands
#if STARBOY_ENABLE_SPEECH
        int cmd;
        while ((cmd = speech_poll()) >= 0) {
            event_t c = { .type = EV_COMMAND, .arg = cmd };
            app_post_event(&c);
        }
#endif

        // 3) hand everything to the brain
        while (xQueueReceive(s_evq, &ev, 0) == pdTRUE)
            brain_handle_event(&ev, now);

        // 4) advance time + animation
        brain_tick(now);

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
