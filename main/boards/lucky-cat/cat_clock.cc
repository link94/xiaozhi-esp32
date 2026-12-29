#include "cat_clock.h"

#include <esp_log.h>
#include <esp_netif_sntp.h>

#include <cstdlib>
#include <ctime>

#define TAG "CatClock"

namespace cat_clock {

// The clock starts in 1970 after a power cut, so any later year means it has been set.
static constexpr int kFirstPlausibleYear = 2026;

void SetTimezone(const std::string& timezone) {
    setenv("TZ", timezone.c_str(), 1);
    tzset();
}

void StartSync() {
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    const esp_err_t err = esp_netif_sntp_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Time sync failed to start: %s", esp_err_to_name(err));
    }
}

std::string Today() {
    const time_t now = time(nullptr);
    tm local = {};
    localtime_r(&now, &local);
    if (local.tm_year + 1900 < kFirstPlausibleYear) {
        return "";
    }
    char date[16];
    strftime(date, sizeof(date), "%Y-%m-%d", &local);
    return date;
}

}  // namespace cat_clock
