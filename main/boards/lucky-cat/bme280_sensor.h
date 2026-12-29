#ifndef BME280_SENSOR_H
#define BME280_SENSOR_H

#include <driver/i2c_master.h>

#include "cat_logic/bme280_math.h"

// Room temperature and humidity. Use it from one task only.
class Bme280Sensor {
public:
    // Added to every reading. Compare with a thermometer after the cat has run for an hour (T061);
    // the ESP32 and the lights warm the case.
    static constexpr float kTemperatureOffset = 0.0f;

    // Returns false when the sensor is missing; the cat then works without room readings.
    bool Start(i2c_master_bus_handle_t bus);
    // Takes about 10 ms. Returns false when there is no valid reading.
    bool Read(float& celsius, float& humidity);

private:
    i2c_master_dev_handle_t device_ = nullptr;
    Bme280Calibration calibration_;

    esp_err_t ReadRegisters(uint8_t address, uint8_t* data, size_t size);
    esp_err_t WriteRegister(uint8_t address, uint8_t value);
};

#endif  // BME280_SENSOR_H
