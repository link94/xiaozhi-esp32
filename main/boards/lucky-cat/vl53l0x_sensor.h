#ifndef VL53L0X_SENSOR_H
#define VL53L0X_SENSOR_H

#include <driver/i2c_master.h>

// The component header has no C++ guard of its own.
extern "C" {
#include <vl53l0x.h>
}

// Distance sensor in continuous long-range mode.
class Vl53l0xSensor {
public:
    // Returns false when the sensor is missing; the cat then works without greeting people.
    bool Start(i2c_master_bus_handle_t bus);

    // Returns false when no new sample is ready. Otherwise sets the distance, which is
    // Presence::kSensorError after a bus error and a large value when nothing is in view.
    bool Read(int& distance_mm);

private:
    vl53l0x_handle_t sensor_ = nullptr;
};

#endif  // VL53L0X_SENSOR_H
