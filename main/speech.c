// speech.c — ESP-SR glue (AFE -> MultiNet), isolated behind speech.h.
//
// ============================ READ THIS FIRST ============================
// ESP-SR's init/config API drifts between releases. The *shape* below is
// stable (init models -> create AFE -> create MultiNet -> register commands ->
// feed mic -> fetch -> detect), and that shape is all the rest of the app
// depends on. When you pull esp-sr via idf_component.yml, open the Waveshare
// esp_sr demo for this board and reconcile the three marked blocks
// (headers, AFE init, MultiNet init) with the version you actually have.
// The command registration, the detect loop, and speech_reload_commands()
// should carry over unchanged.
// =========================================================================
#include "starboy_config.h"
#if STARBOY_ENABLE_SPEECH   // whole file compiles out in logic-only builds
#include "speech.h"
#include "personality.h"
#include "board.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include <string.h>
#include <stdlib.h>

// --- BLOCK 1: headers (names vary by esp-sr version) ---
#include "esp_afe_sr_models.h"
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
#include "model_path.h"

static const char *TAG = "speech";

static srmodel_list_t        *s_models;
static esp_afe_sr_iface_t    *s_afe;
static esp_afe_sr_data_t     *s_afe_data;
static esp_mn_iface_t        *s_mn;
static model_iface_data_t    *s_mn_data;

static QueueHandle_t          s_cmd_q;    // recognized reaction indices
static SemaphoreHandle_t      s_mn_lock;  // guards MultiNet during reload

// Register every personality command with MultiNet. id == table index, so a
// detection hands us back exactly the reaction index the brain wants.
static void register_commands_locked(void) {
    esp_mn_commands_clear();
    int n = personality_count();
    for (int i = 0; i < n; i++) {
        const reaction_t *r = personality_get(i);
        esp_mn_commands_add(i, (char *)r->command);
    }
    esp_mn_commands_update();  // some versions: esp_mn_commands_update(s_mn, s_mn_data)
    ESP_LOGI(TAG, "registered %d commands with MultiNet", n);
}

// Feed task: pump mic audio into the AFE in exact feed-chunk sizes.
static void feed_task(void *arg) {
    int chunk = s_afe->get_feed_chunksize(s_afe_data);
    int ch    = s_afe->get_feed_channel_num(s_afe_data);
    int16_t *buf = malloc(sizeof(int16_t) * chunk * ch);
    while (buf) {
        size_t got = board_mic_read(buf, chunk * ch);
        if (got == (size_t)(chunk * ch)) {
            s_afe->feed(s_afe_data, buf);
        } else {
            vTaskDelay(pdMS_TO_TICKS(10));  // stub mic returns 0; idle politely
        }
    }
    vTaskDelete(NULL);
}

// Detect task: take AFE output, run MultiNet, post recognized command ids.
static void detect_task(void *arg) {
    while (1) {
        afe_fetch_result_t *res = s_afe->fetch(s_afe_data);
        if (!res || res->ret_value == ESP_FAIL) { vTaskDelay(1); continue; }

        xSemaphoreTake(s_mn_lock, portMAX_DELAY);
        esp_mn_state_t st = s_mn->detect(s_mn_data, res->data);
        if (st == ESP_MN_STATE_DETECTED) {
            esp_mn_results_t *r = s_mn->get_results(s_mn_data);
            if (r->num > 0) {
                int id = r->command_id[0];
                ESP_LOGI(TAG, "heard command %d (p=%.2f)", id, r->prob[0]);
                xQueueSend(s_cmd_q, &id, 0);
            }
            s_mn->clean(s_mn_data);  // reset for the next phrase
        }
        xSemaphoreGive(s_mn_lock);
    }
}

esp_err_t speech_init(void) {
    s_cmd_q   = xQueueCreate(8, sizeof(int));
    s_mn_lock = xSemaphoreCreateMutex();

    s_models = esp_srmodel_init("model");   // reads the `model` flash partition

    // --- BLOCK 2: AFE init (single-mic SR). Match to your esp-sr version /
    //     the Waveshare demo. Conceptually: build a config for one real mic
    //     channel, SR type, low-cost mode, then create the AFE instance. ---
    afe_config_t *cfg = afe_config_init("M", s_models, AFE_TYPE_SR, AFE_MODE_LOW_COST);
    cfg->wakenet_init = false;   // gesture-gated: no always-on wake word
    cfg->vad_init     = true;
    s_afe      = esp_afe_handle_from_config(cfg);
    s_afe_data = s_afe->create_from_config(cfg);

    // --- BLOCK 3: MultiNet init (English model from the partition). ---
    char *mn_name = esp_srmodel_filter(s_models, ESP_MN_ENGLISH, NULL);
    if (!mn_name) { ESP_LOGE(TAG, "no English MultiNet model found"); return ESP_FAIL; }
    s_mn      = esp_mn_handle_from_name(mn_name);
    s_mn_data = s_mn->create(mn_name, 6000 /* ms per detect window */);

    xSemaphoreTake(s_mn_lock, portMAX_DELAY);
    register_commands_locked();
    xSemaphoreGive(s_mn_lock);

    xTaskCreatePinnedToCore(feed_task,   "sr_feed",   4096, NULL, 5, NULL, 0);
    xTaskCreatePinnedToCore(detect_task, "sr_detect", 8192, NULL, 5, NULL, 1);
    ESP_LOGI(TAG, "speech pipeline up");
    return ESP_OK;
}

void speech_reload_commands(void) {
    if (!s_mn_lock) return;
    xSemaphoreTake(s_mn_lock, portMAX_DELAY);   // pause detection while swapping
    register_commands_locked();
    xSemaphoreGive(s_mn_lock);
}

int speech_poll(void) {
    int id;
    if (s_cmd_q && xQueueReceive(s_cmd_q, &id, 0) == pdTRUE) return id;
    return -1;
}

#endif // STARBOY_ENABLE_SPEECH
