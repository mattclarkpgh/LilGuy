// board.c — hardware layer for the Waveshare ESP32-S3-Touch-AMOLED-1.8.
//
// DISPLAY is implemented via the board's managed BSP component
// (waveshare/esp32_s3_touch_amoled_1_8), which brings up the SH8601 AMOLED over
// QSPI and an LVGL v9 port for us. The face is drawn as two glowing-eye LVGL
// objects (bright core + soft shadow = glow), updated per frame by the anim
// engine. Audio / IMU / touch / RTC / PMIC are still stubs — graft the matching
// demos (12_i2s_codec, 92_qmi8658_imu, 91_pcf85063_rtc, 90_axp2101_pmu).
#include "board.h"
#include "esp_log.h"
#include "bsp/esp-bsp.h"
#include "lvgl.h"
#include "driver/i2s_std.h"
#include "driver/i2c_master.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "qmi8658.h"
#include "esp_timer.h"
#include "settings.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

static const char *TAG = "board";

// Eye look: bright cyan-white core, soft blue halo, near-black field. Matches
// tools/face_render.py so the panel reads like the GIF previews.
#define COL_BG    0x060A12
#define COL_CORE  0xAAEBFF
#define COL_GLOW  0x2882BE

static lv_obj_t *s_face;        // container we translate/rotate as a whole
static lv_obj_t *s_eye_l, *s_eye_r, *s_mouth;
static bool      s_face_ready;
static face_params_t s_last;    // change-guard so we don't redraw a held frame

static lv_obj_t *make_glow(lv_obj_t *parent) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(COL_CORE), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_color(o, lv_color_hex(COL_GLOW), 0);
    lv_obj_set_style_shadow_width(o, 40, 0);   // the glow
    lv_obj_set_style_shadow_spread(o, 2, 0);
    lv_obj_set_scrollable(o, false);
    return o;
}

static void create_face(void) {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(COL_BG), 0);
    lv_obj_set_scrollable(scr, false);

    s_face = lv_obj_create(scr);
    lv_obj_remove_style_all(s_face);
    lv_obj_set_size(s_face, FACE_W, FACE_H);
    lv_obj_set_pos(s_face, 0, 0);
    lv_obj_set_scrollable(s_face, false);

    s_eye_l = make_glow(s_face);
    s_eye_r = make_glow(s_face);
    s_mouth = make_glow(s_face);
    lv_obj_set_hidden(s_mouth, true);

    memset(&s_last, 0xff, sizeof(s_last));   // force the first frame to draw
    s_face_ready = true;
}

// --- Audio (ES8311 via esp_codec_dev) --------------------------------------
#define SND_RATE    22050   // matches tools/make_sounds.py
#define SND_HDR     44      // canonical WAV header size (our clips)

static i2s_chan_handle_t      s_i2s_tx, s_i2s_rx;
static esp_codec_dev_handle_t s_speaker;
static QueueHandle_t          s_audio_q;   // queued clip names (char[24])

static esp_err_t audio_hw_init(void) {
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(CONFIG_BSP_I2S_NUM, I2S_ROLE_MASTER);
    cc.auto_clear = true;
    if (i2s_new_channel(&cc, &s_i2s_tx, &s_i2s_rx) != ESP_OK) return ESP_FAIL;

    i2s_std_config_t sc = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SND_RATE),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = { .mclk = BSP_I2S_MCLK, .bclk = BSP_I2S_SCLK, .ws = BSP_I2S_LCLK,
                      .dout = BSP_I2S_DOUT, .din = BSP_I2S_DSIN },
    };
    i2s_channel_init_std_mode(s_i2s_tx, &sc);
    i2s_channel_init_std_mode(s_i2s_rx, &sc);

    bsp_i2c_init();
    const audio_codec_data_if_t *data_if = audio_codec_new_i2s_data(&(audio_codec_i2s_cfg_t){
        .port = CONFIG_BSP_I2S_NUM, .tx_handle = s_i2s_tx, .rx_handle = s_i2s_rx });
    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();
    const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&(audio_codec_i2c_cfg_t){
        .port = BSP_I2C_NUM, .addr = ES8311_CODEC_DEFAULT_ADDR, .bus_handle = bsp_i2c_get_handle() });
    if (!data_if || !gpio_if || !ctrl_if) return ESP_FAIL;

    es8311_codec_cfg_t es_cfg = {
        .ctrl_if = ctrl_if, .gpio_if = gpio_if, .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = BSP_POWER_AMP_IO, .use_mclk = true,
        .hw_gain = { .pa_voltage = 5.0, .codec_dac_voltage = 3.3 },
    };
    const audio_codec_if_t *es = es8311_codec_new(&es_cfg);
    if (!es) return ESP_FAIL;

    s_speaker = esp_codec_dev_new(&(esp_codec_dev_cfg_t){
        .dev_type = ESP_CODEC_DEV_TYPE_OUT, .codec_if = es, .data_if = data_if });
    if (!s_speaker) return ESP_FAIL;

    esp_codec_dev_sample_info_t fs = { .bits_per_sample = 16, .channel = 1,
                                       .sample_rate = SND_RATE, .mclk_multiple = 256 };
    esp_codec_dev_open(s_speaker, &fs);
    esp_codec_dev_set_out_vol(s_speaker, g_settings.audio_volume);
    return ESP_OK;
}

void board_set_volume(int vol) {
    if (s_speaker) esp_codec_dev_set_out_vol(s_speaker, vol);
}

// Plays queued clips off a task so the brain never blocks on audio.
static void audio_task(void *arg) {
    static uint8_t buf[2048];   // static: keep this 2 KB off the task stack
    char name[24];
    while (1) {
        if (xQueueReceive(s_audio_q, name, portMAX_DELAY) != pdTRUE) continue;
        char path[160];
        snprintf(path, sizeof(path), "/data/sounds/%s.wav", name);
        FILE *f = fopen(path, "rb");
        if (!f) { ESP_LOGW(TAG, "sound missing: %s", path); continue; }
        ESP_LOGI(TAG, "playing %s", name);
        fseek(f, SND_HDR, SEEK_SET);   // skip the canonical WAV header
        size_t n, total = 0;
        int werr = ESP_CODEC_DEV_OK;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
            werr = esp_codec_dev_write(s_speaker, buf, (int)n);
            if (werr != ESP_CODEC_DEV_OK) break;
            total += n;
        }
        fclose(f);
        if (werr != ESP_CODEC_DEV_OK)
            ESP_LOGE(TAG, "play %s: write err %d after %u bytes", name, werr, (unsigned)total);
        else
            ESP_LOGI(TAG, "played %s (%u bytes)", name, (unsigned)total);
    }
}

static void audio_init(void) {
    if (audio_hw_init() != ESP_OK) { ESP_LOGE(TAG, "audio init failed"); return; }
    s_audio_q = xQueueCreate(4, sizeof(char[24]));
    xTaskCreate(audio_task, "audio", 8192, NULL, 4, NULL);
    ESP_LOGI(TAG, "audio up (ES8311 @ %d Hz)", SND_RATE);
}

// --- IMU (QMI8658) gesture detection ---------------------------------------
// Tunable thresholds live in settings.json (g_settings). These two are fixed.
#define IMU_PERIOD_MS  20
#define IMU_REST       9.81f

static qmi8658_dev_t s_imu;
static QueueHandle_t s_imu_q;

static void imu_post(event_type_t t) {
    event_t e = { .type = t };
    if (s_imu_q) xQueueSend(s_imu_q, &e, 0);
}

static esp_err_t imu_detect_addr(uint8_t *addr) {
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    const uint8_t cands[] = { QMI8658_ADDRESS_HIGH, QMI8658_ADDRESS_LOW };
    for (int i = 0; i < 2; i++)
        if (i2c_master_probe(bus, cands[i], 100) == ESP_OK) { *addr = cands[i]; return ESP_OK; }
    return ESP_ERR_NOT_FOUND;
}

static esp_err_t imu_configure(void) {
    qmi8658_write_register(&s_imu, 0x60, 0xB0);      // soft reset
    vTaskDelay(pdMS_TO_TICKS(20));
    qmi8658_write_register(&s_imu, QMI8658_CTRL1, 0x60);
    qmi8658_set_accel_range(&s_imu, QMI8658_ACCEL_RANGE_4G);
    qmi8658_set_accel_odr(&s_imu, QMI8658_ACCEL_ODR_250HZ);
    qmi8658_set_gyro_range(&s_imu, QMI8658_GYRO_RANGE_256DPS);
    qmi8658_set_gyro_odr(&s_imu, QMI8658_GYRO_ODR_250HZ);
    qmi8658_set_accel_unit_mps2(&s_imu, true);
    qmi8658_set_gyro_unit_dps(&s_imu, true);
    return qmi8658_enable_sensors(&s_imu, QMI8658_ENABLE_ACCEL | QMI8658_ENABLE_GYRO);
}

static void imu_task(void *arg) {
    uint32_t still_ms = 0, last_shake = 0, last_pickup = 0, last_log = 0;
    bool flipped = false;
    while (1) {
        bool ready = false;
        qmi8658_data_t d = {0};
        if (qmi8658_is_data_ready(&s_imu, &ready) == ESP_OK && ready &&
            qmi8658_read_sensor_data(&s_imu, &d) == ESP_OK) {

            float mag    = sqrtf(d.accelX * d.accelX + d.accelY * d.accelY + d.accelZ * d.accelZ);
            float motion = fabsf(mag - IMU_REST);
            float gmag   = sqrtf(d.gyroX * d.gyroX + d.gyroY * d.gyroY + d.gyroZ * d.gyroZ);
            float sens   = g_settings.sensitivity < 0.05f ? 0.05f : g_settings.sensitivity;
            bool moving  = (motion > g_settings.move / sens) || (gmag > g_settings.gyro_move / sens);
            uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);

            // Flip (orientation) — only judged when still, so a shake's accelZ
            // spike doesn't count. At rest this board reads az ~ -10 screen-up,
            // so az > +threshold means it's actually been turned over.
            if (!moving) {
                if (d.accelZ > g_settings.flip_z && !flipped) {
                    flipped = true; imu_post(EV_FLIP);
                    ESP_LOGI("imu", "FLIP az=%.1f", d.accelZ);
                } else if (d.accelZ < -g_settings.flip_z) {
                    flipped = false;
                }
            }

            // Shake, with a cooldown so it doesn't spam.
            if (now - last_shake > g_settings.shake_cooldown_ms) {
                if (motion > g_settings.shake_hard / sens) {
                    imu_post(EV_SHAKE_HARD); last_shake = now;
                    ESP_LOGI("imu", "SHAKE_HARD motion=%.1f", motion);
                } else if (motion > g_settings.shake_soft / sens) {
                    imu_post(EV_SHAKE_SOFT); last_shake = now;
                    ESP_LOGI("imu", "SHAKE_SOFT motion=%.1f", motion);
                }
            }

            // Pickup = motion onset after being still a beat.
            if (moving) {
                if (still_ms > g_settings.still_before_pickup_ms && now - last_pickup > g_settings.pickup_cooldown_ms) {
                    imu_post(EV_PICKUP); last_pickup = now;
                    ESP_LOGI("imu", "PICKUP (still %ums)", (unsigned)still_ms);
                }
                still_ms = 0;
            } else if (still_ms < 60000) {
                still_ms += IMU_PERIOD_MS;
            }

            // Tuning log while you're handling it (quiet at rest).
            if (moving && now - last_log > 400) {
                ESP_LOGI("imu", "mag=%.1f motion=%.1f gyro=%.0f az=%.1f", mag, motion, gmag, d.accelZ);
                last_log = now;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(IMU_PERIOD_MS));
    }
}

static void imu_init(void) {
    uint8_t addr = 0;
    if (imu_detect_addr(&addr) != ESP_OK) { ESP_LOGE(TAG, "QMI8658 not found"); return; }
    if (qmi8658_init(&s_imu, bsp_i2c_get_handle(), addr) != ESP_OK ||
        imu_configure() != ESP_OK) {
        ESP_LOGE(TAG, "imu init failed");
        return;
    }
    s_imu_q = xQueueCreate(8, sizeof(event_t));
    xTaskCreate(imu_task, "imu", 4096, NULL, 3, NULL);
    ESP_LOGI(TAG, "imu up (QMI8658 @ 0x%02x)", addr);
}

esp_err_t board_init(void) {
    ESP_LOGI(TAG, "starting display (Waveshare AMOLED BSP)");
    lv_display_t *disp = bsp_display_start();
    if (!disp) { ESP_LOGE(TAG, "bsp_display_start failed"); return ESP_FAIL; }
    bsp_display_brightness_set(85);
    if (!bsp_display_lock(0)) { ESP_LOGE(TAG, "LVGL lock failed"); return ESP_FAIL; }
    create_face();
    bsp_display_unlock();
    ESP_LOGI(TAG, "display up");
    audio_init();
    imu_init();
    return ESP_OK;
}

// --- Display: draw one resolved face frame ---------------------------------
void board_draw_face(const face_params_t *p) {
    if (!s_face_ready) return;
    if (memcmp(p, &s_last, sizeof(*p)) == 0) return;   // held frame -> skip
    s_last = *p;
    if (!bsp_display_lock(0)) return;

    // Whole-face translate + rotation (spin/wiggle/dizzy use rot).
    lv_obj_set_pos(s_face, (int32_t)p->fx, (int32_t)p->fy);
    lv_obj_set_style_transform_pivot_x(s_face, FACE_W / 2, 0);
    lv_obj_set_style_transform_pivot_y(s_face, FACE_EYE_Y, 0);
    lv_obj_set_style_transform_rotation(s_face, (int32_t)(p->rot * 10), 0);  // 0.1deg

    float open = p->openness < 0.04f ? 0.04f : p->openness;
    int rx = (int)(FACE_EYE_R * p->scale);
    int ry = (int)(FACE_EYE_R * p->scale * open);
    // Heart/arc shapes are approximated as flattened eyes for now; the raster
    // clip path (drawn frames) will render them exactly.
    if (p->shape == SHAPE_SQUINT || p->shape == SHAPE_ARC_UP || p->shape == SHAPE_ARC_DOWN)
        ry = (int)(ry * 0.45f);
    if (rx < 2) rx = 2;
    if (ry < 1) ry = 1;

    lv_obj_t *eyes[2] = { s_eye_l, s_eye_r };
    int sign[2] = { -1, +1 };
    for (int i = 0; i < 2; i++) {
        int cx = FACE_W / 2 + sign[i] * FACE_EYE_DX + (int)p->ex;
        int cy = FACE_EYE_Y + (int)p->ey;
        lv_obj_set_size(eyes[i], 2 * rx, 2 * ry);
        lv_obj_set_pos(eyes[i], cx - rx, cy - ry);
    }

    if (p->mouth == MOUTH_O || p->mouth == MOUTH_OPEN) {
        int mw = (p->mouth == MOUTH_OPEN) ? 68 : 52;
        int mh = (p->mouth == MOUTH_OPEN) ? 36 : 60;
        lv_obj_set_size(s_mouth, mw, mh);
        lv_obj_set_pos(s_mouth, FACE_W / 2 - mw / 2, (int)(FACE_H * 0.62f) - mh / 2);
        lv_obj_set_hidden(s_mouth, false);
    } else {
        lv_obj_set_hidden(s_mouth, true);
    }

    bsp_display_unlock();
}

// "Listening" accent / sleepy dim, via panel brightness.
void board_set_eyes_attentive(void) { bsp_display_brightness_set(100); }
void board_set_eyes_neutral(void)   { bsp_display_brightness_set(85); }
void board_set_brightness_low(void) { bsp_display_brightness_set(30); }

// --- Audio -----------------------------------------------------------------
void board_play_sound(const char *clip) {
    if (!clip || !clip[0] || !s_audio_q) return;
    char name[24];
    strncpy(name, clip, sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    if (xQueueSend(s_audio_q, name, 0) != pdTRUE)   // non-blocking
        ESP_LOGW(TAG, "audio queue full, dropped %s", name);
}
size_t board_mic_read(int16_t *buf, size_t max_samples) {
    (void)buf; (void)max_samples;
    // TODO: read I2S frames from the ES8311 ADC (16 kHz / 16-bit / mono).
    return 0;
}

// --- Haptics ---------------------------------------------------------------
void board_haptic(haptic_t pattern) {
    static const char *n[] = {"none", "short", "double", "pulse"};
    ESP_LOGI(TAG, "buzz: %s", n[pattern]);
    // TODO: drive the vibration motor (GPIO/LEDC) with the pattern.
}

// --- Sensors ---------------------------------------------------------------
bool board_poll_event(event_t *out) {
    if (s_imu_q && xQueueReceive(s_imu_q, out, 0) == pdTRUE) return true;
    return false;
}

// --- Environment -----------------------------------------------------------
bool board_is_night(void) {
    // TODO: read PCF85063 (91_pcf85063_rtc); true outside waking hours.
    return false;
}
bool board_battery_low(void) {
    // TODO: read AXP2101 (90_axp2101_pmu).
    return false;
}
