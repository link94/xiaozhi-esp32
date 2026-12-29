#include "bme280_sensor.h"

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define TAG "Bme280Sensor"

namespace {

constexpr uint8_t kAddress = 0x76;
constexpr uint8_t kChipId = 0x60;  // a BMP280, which has no humidity sensor, answers 0x58
constexpr int kTimeoutMs = 50;

constexpr uint8_t kRegCalibrationT = 0x88;
constexpr uint8_t kRegCalibrationH1 = 0xA1;
constexpr uint8_t kRegId = 0xD0;
constexpr uint8_t kRegCalibrationH2 = 0xE1;
constexpr uint8_t kRegControlHumidity = 0xF2;
constexpr uint8_t kRegControl = 0xF4;
constexpr uint8_t kRegTemperature = 0xFA;
// One temperature sample, no pressure, one measurement and back to sleep: this warms it least.
constexpr uint8_t kMeasureOnce = 0b001'000'01;

}  // namespace

esp_err_t Bme280Sensor::ReadRegisters(uint8_t address, uint8_t* data, size_t size) {
    return i2c_master_transmit_receive(device_, &address, 1, data, size, kTimeoutMs);
}

esp_err_t Bme280Sensor::WriteRegister(uint8_t address, uint8_t value) {
    const uint8_t data[] = {address, value};
    return i2c_master_transmit(device_, data, sizeof(data), kTimeoutMs);
}

bool Bme280Sensor::Start(i2c_master_bus_handle_t bus) {
    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = kAddress;
    config.scl_speed_hz = 400000;
    esp_err_t err = i2c_master_bus_add_device(bus, &config, &device_);

    uint8_t id = 0, t[6] = {}, h1 = 0, h[7] = {};
    if (err == ESP_OK) {
        err = ReadRegisters(kRegId, &id, 1);
    }
    if (err == ESP_OK && id != kChipId) {
        ESP_LOGE(TAG, "Chip 0x%02x is not a BME280", id);
        err = ESP_ERR_NOT_SUPPORTED;
    }
    if (err == ESP_OK) {
        err = ReadRegisters(kRegCalibrationT, t, sizeof(t));
    }
    if (err == ESP_OK) {
        err = ReadRegisters(kRegCalibrationH1, &h1, 1);
    }
    if (err == ESP_OK) {
        err = ReadRegisters(kRegCalibrationH2, h, sizeof(h));
    }
    if (err == ESP_OK) {
        err = WriteRegister(kRegControlHumidity, 1);  // one sample
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Sensor not available (%s), room readings are disabled",
                 esp_err_to_name(err));
        if (device_ != nullptr) {
            i2c_master_bus_rm_device(device_);
            device_ = nullptr;
        }
        return false;
    }

    calibration_.t1 = t[0] | t[1] << 8;
    calibration_.t2 = t[2] | t[3] << 8;
    calibration_.t3 = t[4] | t[5] << 8;
    calibration_.h1 = h1;
    calibration_.h2 = h[0] | h[1] << 8;
    calibration_.h3 = h[2];
    // Two signed 12-bit values share the byte in the middle.
    calibration_.h4 = static_cast<int8_t>(h[3]) * 16 | (h[4] & 0x0F);
    calibration_.h5 = static_cast<int8_t>(h[5]) * 16 | h[4] >> 4;
    calibration_.h6 = static_cast<int8_t>(h[6]);
    return true;
}

bool Bme280Sensor::Read(float& celsius, float& humidity) {
    if (device_ == nullptr) {
        return false;
    }
    uint8_t data[5] = {};
    esp_err_t err = WriteRegister(kRegControl, kMeasureOnce);
    if (err == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(10) + 1);
        err = ReadRegisters(kRegTemperature, data, sizeof(data));
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Read failed: %s", esp_err_to_name(err));
        return false;
    }
    const int32_t raw_temperature = data[0] << 12 | data[1] << 4 | data[2] >> 4;
    const int32_t raw_humidity = data[3] << 8 | data[4];
    if (raw_temperature == 0x80000 || raw_humidity == 0x8000) {
        return false;  // not measured, for example after the sensor lost power
    }
    const float fine = Bme280Fine(calibration_, raw_temperature);
    celsius = Bme280Celsius(fine) + kTemperatureOffset;
    humidity = Bme280Humidity(calibration_, raw_humidity, fine);
    return true;
}
