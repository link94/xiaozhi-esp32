#include "vl53l0x_sensor.h"

#include <esp_log.h>

#include "cat_logic/presence.h"

#define TAG "Vl53l0xSensor"

static constexpr int kNothingInViewMm = 8190;

bool Vl53l0xSensor::Start(i2c_master_bus_handle_t bus) {
    esp_err_t err = vl53l0x_create(&sensor_, bus);
    if (err == ESP_OK) {
        err = vl53l0x_init(sensor_);
    }
    if (err == ESP_OK) {
        err = vl53l0x_set_profile(sensor_, VL53L0X_PROFILE_LONG_RANGE);
    }
    if (err == ESP_OK) {
        err = vl53l0x_set_mode(sensor_, VL53L0X_MODE_CONTINUOUS);
    }
    if (err == ESP_OK) {
        err = vl53l0x_start_measurement(sensor_);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Sensor not available (%s), greeting is disabled", esp_err_to_name(err));
        if (sensor_ != nullptr) {
            vl53l0x_destroy(sensor_);
            sensor_ = nullptr;
        }
        return false;
    }
    return true;
}

bool Vl53l0xSensor::Read(int& distance_mm) {
    if (sensor_ == nullptr) {
        return false;
    }
    bool ready = false;
    vl53l0x_data_t data = {};
    esp_err_t err = vl53l0x_get_ready(sensor_, &ready);
    if (err == ESP_OK && !ready) {
        return false;
    }
    if (err == ESP_OK) {
        err = vl53l0x_get_data(sensor_, &data);
    }
    if (err == ESP_OK) {
        err = vl53l0x_clear_interrupt_mask(sensor_);
    }
    if (err != ESP_OK) {
        distance_mm = Presence::kSensorError;
    } else {
        distance_mm = data.valid ? data.distance_mm : kNothingInViewMm;
    }
    return true;
}
