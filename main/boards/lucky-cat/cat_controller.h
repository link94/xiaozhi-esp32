#ifndef CAT_CONTROLLER_H
#define CAT_CONTROLLER_H

#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <atomic>
#include <string>

#include "cat_display.h"
#include "cat_logic/cat_profile.h"
#include "cat_logic/cat_state.h"
#include "cat_logic/conversation.h"
#include "cat_logic/presence.h"
#include "cat_outputs.h"
#include "cat_pairing.h"
#include "vl53l0x_sensor.h"

enum class CatEvent { kTap, kDoubleTap, kHold, kGoodNews };

// Runs the cat's personality in its own task. It does not depend on the network, so the cat greets
// people even while the assistant waits for Wi-Fi or for its server.
class CatController {
public:
    CatController(CatDisplay* display, CatPairing& pairing, i2c_master_bus_handle_t sensor_bus);

    // Call once the audio service can be used.
    void Start();
    // Safe to call from any task.
    void Send(CatEvent event);
    void ApplyProfile(const CatProfile& profile);
    CatState state() const { return state_; }

private:
    CatDisplay* display_;
    CatPairing& pairing_;
    i2c_master_bus_handle_t sensor_bus_;
    QueueHandle_t events_;
    CatOutputs outputs_;
    Vl53l0xSensor distance_;
    Presence presence_;
    CatStateMachine state_machine_;
    Conversation conversation_;
    // Until when a second double tap accepts sending the voice to outside services; 0 when not
    // asking.
    int64_t consent_until_ms_ = 0;
    // When to show the fortune after the opening effect; 0 when none is waiting.
    int64_t reveal_fortune_at_ms_ = 0;
    std::string fortune_banner_;
    std::string pairing_code_;
    std::atomic<CatState> state_ = CatState::kIdle;
    std::atomic<int> light_percent_ = 100;

    void Run();
    void HandleEvent(CatEvent event, int64_t now_ms);
    void ReadDistance(int64_t now_ms);
    void ShowState(CatState state, int64_t now_ms);
    void RevealFortune();
    void UpdateBanner();
    void FollowConversation(int64_t now_ms);
    void StartConversation(int64_t now_ms);
};

#endif  // CAT_CONTROLLER_H
