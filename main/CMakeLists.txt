# The main component. cJSON and the console come with ESP-IDF; esp-sr and
# littlefs are pulled as managed components (see idf_component.yml).
idf_component_register(
    SRCS
        "app_main.c"
        "state.c"
        "personality.c"
        "settings.c"
        "brain.c"
        "anim.c"
        "speech.c"
        "board.c"
        "console.c"
    INCLUDE_DIRS "."
    REQUIRES
        json                        # cJSON (bundled with IDF)
        console                     # esp_console for the serial REPL
        esp_timer
        nvs_flash
        esp32_s3_touch_amoled_1_8   # AMOLED + touch + LVGL v9 BSP
        lvgl__lvgl                  # LVGL v9 (pulled in by the BSP)
        esp_driver_i2c              # I2C for the ES8311 codec + QMI8658 IMU
        qmi8658                     # IMU driver
        # esp-sr                    # (voice) re-add when STARBOY_ENABLE_SPEECH=1
    PRIV_REQUIRES
        littlefs        # personality.json + assets live on a LittleFS partition
)

# Build data/ (personality.json + clips + sounds) into the `storage` partition
# and flash it alongside the app. Re-run `idf.py flash` after editing data/,
# or push just this image: `idf.py storage-flash` (target name may vary).
littlefs_create_partition_image(storage "${CMAKE_CURRENT_SOURCE_DIR}/../data" FLASH_IN_PROJECT)

# LVGL v9 trips -Werror=attributes on some toolchains; relax it just for LVGL
# (mirrors the Waveshare demo's CMakeLists).
idf_build_get_property(build_components BUILD_COMPONENTS)
if("lvgl__lvgl" IN_LIST build_components)
    idf_component_get_property(LVGL_LIB lvgl__lvgl COMPONENT_LIB)
    if(TARGET ${LVGL_LIB})
        target_compile_options(${LVGL_LIB} PRIVATE -Wno-error=attributes)
    endif()
endif()
