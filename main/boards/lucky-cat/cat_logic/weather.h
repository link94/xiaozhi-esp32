#ifndef WEATHER_H
#define WEATHER_H

// Changes the face while the cat reads the forecast.
enum class Mood { kNone, kSunny, kRainy };

// For the WMO weather codes that Open-Meteo uses.
inline const char* WeatherText(int code) {
    switch (code) {
        case 0:
            return "trời quang";
        case 1:
            return "nắng, ít mây";
        case 2:
            return "có mây từng lúc";
        case 3:
            return "nhiều mây";
        case 45:
        case 48:
            return "sương mù";
        case 51:
        case 53:
        case 55:
            return "mưa phùn";
        case 56:
        case 57:
        case 66:
        case 67:
            return "mưa lạnh đóng băng";
        case 61:
        case 80:
            return "mưa nhỏ";
        case 63:
        case 81:
            return "mưa vừa";
        case 65:
        case 82:
            return "mưa to";
        case 71:
        case 73:
        case 75:
        case 77:
        case 85:
        case 86:
            return "có tuyết";
        case 95:
        case 96:
        case 97:
        case 99:
            return "mưa dông";
        default:
            return "không rõ";
    }
}

inline Mood WeatherMood(int code) {
    return code >= 0 && code <= 2 ? Mood::kSunny : code >= 51 ? Mood::kRainy : Mood::kNone;
}

#endif  // WEATHER_H
