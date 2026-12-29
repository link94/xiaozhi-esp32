#include "cat_profile_json.h"

#include <cJSON.h>

#include <memory>

using JsonPtr = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

static void AddNumberOrNull(cJSON* root, const char* name, const std::optional<double>& value) {
    if (value.has_value()) {
        cJSON_AddNumberToObject(root, name, *value);
    } else {
        cJSON_AddNullToObject(root, name);
    }
}

std::string ProfileToJson(const CatProfile& profile) {
    JsonPtr root(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddStringToObject(root.get(), "catName", profile.cat_name.c_str());
    cJSON_AddStringToObject(root.get(), "ownerTitle", profile.owner_title.c_str());
    cJSON_AddStringToObject(root.get(), "locationName", profile.location_name.c_str());
    AddNumberOrNull(root.get(), "latitude", profile.latitude);
    AddNumberOrNull(root.get(), "longitude", profile.longitude);
    cJSON_AddStringToObject(root.get(), "timezone", profile.timezone.c_str());
    cJSON_AddNumberToObject(root.get(), "volume", profile.volume);
    cJSON_AddNumberToObject(root.get(), "screenBrightness", profile.screen_brightness);
    cJSON_AddNumberToObject(root.get(), "ledBrightness", profile.led_brightness);
    cJSON_AddBoolToObject(root.get(), "quietEnabled", profile.quiet_enabled);
    cJSON_AddStringToObject(root.get(), "quietStart", profile.quiet_start.c_str());
    cJSON_AddStringToObject(root.get(), "quietEnd", profile.quiet_end.c_str());
    std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_PrintUnformatted(root.get()),
                                                      cJSON_free);
    return text != nullptr ? text.get() : "";
}

bool ApplyProfileJson(const std::string& json, CatProfile& profile) {
    JsonPtr root(cJSON_ParseWithOpts(json.c_str(), nullptr, true), cJSON_Delete);
    if (!cJSON_IsObject(root.get())) {
        return false;
    }

    CatProfile changed = profile;
    bool ok = true;
    const auto read_string = [&](const char* name, std::string& value) {
        const cJSON* item = cJSON_GetObjectItemCaseSensitive(root.get(), name);
        if (item == nullptr) {
            return;
        }
        ok = ok && cJSON_IsString(item);
        if (ok) {
            value = item->valuestring;
        }
    };
    const auto read_int = [&](const char* name, int& value) {
        const cJSON* item = cJSON_GetObjectItemCaseSensitive(root.get(), name);
        if (item == nullptr) {
            return;
        }
        ok = ok && cJSON_IsNumber(item) && item->valuedouble == item->valueint;
        if (ok) {
            value = item->valueint;
        }
    };
    const auto read_optional = [&](const char* name, std::optional<double>& value) {
        const cJSON* item = cJSON_GetObjectItemCaseSensitive(root.get(), name);
        if (item == nullptr) {
            return;
        }
        ok = ok && (cJSON_IsNumber(item) || cJSON_IsNull(item));
        if (ok) {
            value = cJSON_IsNull(item) ? std::nullopt : std::optional<double>(item->valuedouble);
        }
    };

    read_string("catName", changed.cat_name);
    read_string("ownerTitle", changed.owner_title);
    read_string("locationName", changed.location_name);
    read_optional("latitude", changed.latitude);
    read_optional("longitude", changed.longitude);
    read_string("timezone", changed.timezone);
    read_int("volume", changed.volume);
    read_int("screenBrightness", changed.screen_brightness);
    read_int("ledBrightness", changed.led_brightness);
    if (const cJSON* item = cJSON_GetObjectItemCaseSensitive(root.get(), "quietEnabled")) {
        ok = ok && cJSON_IsBool(item);
        changed.quiet_enabled = cJSON_IsTrue(item);
    }
    read_string("quietStart", changed.quiet_start);
    read_string("quietEnd", changed.quiet_end);

    if (!ok || !IsValid(changed)) {
        return false;
    }
    profile = changed;
    return true;
}

cJSON* NightLightToJson(const NightLight& light) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "enabled", light.enabled);
    cJSON_AddNumberToObject(root, "brightness", light.brightness);
    cJSON_AddNumberToObject(root, "offAfterMinutes", light.off_after_minutes);
    return root;
}

std::optional<NightLight> ParseNightLight(const std::string& json) {
    JsonPtr root(cJSON_ParseWithOpts(json.c_str(), nullptr, true), cJSON_Delete);
    const cJSON* enabled = cJSON_GetObjectItemCaseSensitive(root.get(), "enabled");
    const cJSON* brightness = cJSON_GetObjectItemCaseSensitive(root.get(), "brightness");
    const cJSON* minutes = cJSON_GetObjectItemCaseSensitive(root.get(), "offAfterMinutes");
    const auto is_int = [](const cJSON* item) {
        return cJSON_IsNumber(item) && item->valuedouble == item->valueint;
    };
    if (!cJSON_IsBool(enabled) || !is_int(brightness) || !is_int(minutes)) {
        return std::nullopt;
    }
    const NightLight light{static_cast<bool>(cJSON_IsTrue(enabled)), brightness->valueint,
                           minutes->valueint};
    return light.IsValid() ? std::optional(light) : std::nullopt;
}
