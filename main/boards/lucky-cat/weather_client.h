#ifndef WEATHER_CLIENT_H
#define WEATHER_CLIENT_H

#include <cstdint>
#include <expected>
#include <string>

struct Forecast {
    std::string place;
    int code = -1;
    double min_celsius = 0;
    double max_celsius = 0;
    int rain_percent = 0;
};

// Today's forecast from Open-Meteo for the place in the profile. Only the coordinates are sent.
// Use it from one task only.
class WeatherClient {
public:
    // Waits for the network when there is no recent result. The error is for the owner to read.
    // shortcut: blocks the assistant's main loop for up to kTimeoutMs; fetch in a task of its own
    // if the cat feels slow while it looks up the weather.
    std::expected<Forecast, std::string> GetToday();

private:
    static constexpr int kTimeoutMs = 5000;
    static constexpr int64_t kKeepUs = 30LL * 60 * 1000 * 1000;

    std::string cached_url_;
    std::string cached_date_;
    int64_t cached_at_us_ = 0;
    Forecast cached_;
};

#endif  // WEATHER_CLIENT_H
