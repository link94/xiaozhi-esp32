#ifndef BME280_MATH_H
#define BME280_MATH_H

#include <cstdint>

// The compensation formulas from the Bosch BME280 datasheet, floating-point version.
struct Bme280Calibration {
    uint16_t t1 = 0;
    int16_t t2 = 0, t3 = 0;
    uint8_t h1 = 0, h3 = 0;
    int16_t h2 = 0, h4 = 0, h5 = 0;
    int8_t h6 = 0;
};

inline float Bme280Fine(const Bme280Calibration& c, int32_t raw) {
    const float a = (raw / 16384.0f - c.t1 / 1024.0f) * c.t2;
    const float b = raw / 131072.0f - c.t1 / 8192.0f;
    return a + b * b * c.t3;
}

inline float Bme280Celsius(float fine) { return fine / 5120.0f; }

inline float Bme280Humidity(const Bme280Calibration& c, int32_t raw, float fine) {
    const float t = fine - 76800.0f;
    float h = (raw - (c.h4 * 64.0f + c.h5 / 16384.0f * t)) *
              (c.h2 / 65536.0f *
               (1.0f + c.h6 / 67108864.0f * t * (1.0f + c.h3 / 67108864.0f * t)));
    h *= 1.0f - c.h1 * h / 524288.0f;
    return h < 0 ? 0 : h > 100 ? 100 : h;
}

#endif  // BME280_MATH_H
