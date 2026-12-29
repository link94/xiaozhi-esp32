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
    // The pool alone is not enough: some of its servers never answer on some networks.
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(
        3, ESP_SNTP_SERVER_LIST("time.google.com", "time.cloudflare.com", "pool.ntp.org"));
    const esp_err_t err = esp_netif_sntp_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Time sync failed to start: %s", esp_err_to_name(err));
    }
}

int64_t Now() {
    const time_t now = time(nullptr);
    tm local = {};
    localtime_r(&now, &local);
    return local.tm_year + 1900 < kFirstPlausibleYear ? 0 : now;
}

static std::string Format(const char* format) {
    const time_t now = Now();
    if (now == 0) {
        return "";
    }
    tm local = {};
    localtime_r(&now, &local);
    char text[24];
    strftime(text, sizeof(text), format, &local);
    return text;
}

std::string NowText() { return Format("%Y-%m-%dT%H:%M"); }

std::string Today() { return Format("%Y-%m-%d"); }

}  // namespace cat_clock
