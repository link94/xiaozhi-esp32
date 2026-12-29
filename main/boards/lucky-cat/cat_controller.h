#ifndef CAT_CONTROLLER_H
#define CAT_CONTROLLER_H

#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "cat_display.h"
#include "cat_logic/cat_state.h"
#include "cat_logic/presence.h"
#include "cat_outputs.h"
#include "vl53l0x_sensor.h"

enum class CatTouch { kTap, kDoubleTap, kHold };

// Runs the cat's personality in its own task. It does not depend on the network, so the cat greets
// people even while the assistant waits for Wi-Fi or for its server.
class CatController {
public:
    CatController(CatDisplay* display, i2c_master_bus_handle_t sensor_bus);

    // Call once the audio service can be used.
    void Start();
    // Safe to call from any task.
    void OnTouch(CatTouch touch);

private:
    CatDisplay* display_;
    i2c_master_bus_handle_t sensor_bus_;
    QueueHandle_t touches_;
    CatOutputs outputs_;
    Vl53l0xSensor distance_;
    Presence presence_;
    CatStateMachine state_machine_;
    // When to show the fortune after the opening effect; 0 when none is waiting.
    int64_t reveal_fortune_at_ms_ = 0;

    void Run();
    void HandleTouch(CatTouch touch, int64_t now_ms);
    void ReadDistance(int64_t now_ms);
    void ShowState(CatState state, int64_t now_ms);
    void RevealFortune();
};

#endif  // CAT_CONTROLLER_H
