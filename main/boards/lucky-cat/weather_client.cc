#include "weather_client.h"

#include <cJSON.h>
#include <esp_log.h>
#include <esp_timer.h>

#include <cstdio>
#include <memory>

#include "board.h"
#include "cat_clock.h"
#include "cat_storage.h"

#define TAG "WeatherClient"

namespace {

constexpr char kFailed[] = "Không lấy được dự báo thời tiết, thử lại sau";
constexpr size_t kMaxReply = 4096;

// The first, and only, day of a daily value.
const cJSON* Today(const cJSON* daily, const char* name) {
    return cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(daily, name), 0);
}

bool Parse(const std::string& json, Forecast& forecast) {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_Parse(json.c_str()), cJSON_Delete);
    const cJSON* daily = cJSON_GetObjectItemCaseSensitive(root.get(), "daily");
    const cJSON* code = Today(daily, "weather_code");
    const cJSON* min = Today(daily, "temperature_2m_min");
    const cJSON* max = Today(daily, "temperature_2m_max");
    const cJSON* rain = Today(daily, "precipitation_probability_max");
    if (!cJSON_IsNumber(code) || !cJSON_IsNumber(min) || !cJSON_IsNumber(max) ||
        !cJSON_IsNumber(rain)) {
        return false;
    }
    forecast.code = code->valueint;
    forecast.min_celsius = min->valuedouble;
    forecast.max_celsius = max->valuedouble;
    forecast.rain_percent = rain->valueint;
    return true;
}

}  // namespace

std::expected<Forecast, std::string> WeatherClient::GetToday() {
    const CatProfile profile = cat_storage::LoadProfile();
    if (!profile.latitude.has_value() || !profile.longitude.has_value()) {
        return std::unexpected("Chưa cài khu vực. Hãy chọn khu vực thời tiết trong app của mèo");
    }
    char url[256];
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min,"
             "precipitation_probability_max&timezone=auto&forecast_days=1",
             *profile.latitude, *profile.longitude);

    const std::string date = cat_clock::Today();
    if (cached_url_ != url || cached_date_ != date ||
        esp_timer_get_time() - cached_at_us_ >= kKeepUs) {
        auto http = Board::GetInstance().GetNetwork()->CreateHttp(0);
        http->SetTimeout(kTimeoutMs);
        if (auto opened = http->Open("GET", url); !opened) {
            ESP_LOGE(TAG, "Request failed: %s", opened.error().ToString().c_str());
            return std::unexpected(kFailed);
        }
        const auto status = http->GetStatusCode();
        if (!status || *status != 200 || http->GetBodyLength() > kMaxReply) {
            ESP_LOGE(TAG, "Unexpected answer, status %d", status ? *status : 0);
            return std::unexpected(kFailed);
        }
        Forecast forecast;
        if (!Parse(http->ReadAll(), forecast)) {
            ESP_LOGE(TAG, "Unexpected forecast");
            return std::unexpected(kFailed);
        }
        cached_ = forecast;
        cached_url_ = url;
        cached_date_ = date;
        cached_at_us_ = esp_timer_get_time();
    }
    cached_.place = profile.location_name;
    return cached_;
}
