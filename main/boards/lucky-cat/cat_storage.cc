#include "cat_storage.h"

#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>

#include "cat_profile_json.h"
#include "settings.h"

#define TAG "CatStorage"

namespace cat_storage {

CatProfile LoadProfile() {
    CatProfile profile;
    const std::string json = Settings("cat").GetString("profile");
    if (!json.empty() && !ApplyProfileJson(json, profile)) {
        ESP_LOGE(TAG, "Stored profile is invalid, using the defaults");
    }
    // The assistant can change these two by voice and keeps them in its own settings.
    CatProfile adjusted = profile;
    adjusted.volume = Settings("audio").GetInt("output_volume", profile.volume);
    adjusted.screen_brightness = Settings("display").GetInt("brightness", profile.screen_brightness);
    return IsValid(adjusted) ? adjusted : profile;
}

bool SaveProfile(const CatProfile& profile) {
    const std::string json = ProfileToJson(profile);
    Settings("cat", true).SetString("profile", json);
    Settings("audio", true).SetInt("output_volume", profile.volume);
    Settings("display", true).SetInt("brightness", profile.screen_brightness);
    return ProfileToJson(LoadProfile()) == json;
}

void FactoryReset() {
    ESP_LOGW(TAG, "Factory reset");
    xTaskCreate(
        [](void*) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            const esp_err_t err = nvs_flash_erase();
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Erase failed: %s", esp_err_to_name(err));
            }
            esp_restart();
        },
        "cat_reset", 4096, nullptr, 5, nullptr);
}

}  // namespace cat_storage
