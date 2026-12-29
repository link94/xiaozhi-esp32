#ifndef CAT_CONTROLLER_H
#define CAT_CONTROLLER_H

#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <atomic>
#include <cmath>
#include <mutex>
#include <optional>
#include <string>

#include "bme280_sensor.h"
#include "cat_display.h"
#include "cat_logic/cat_profile.h"
#include "cat_logic/cat_state.h"
#include "cat_logic/conversation.h"
#include "cat_logic/night_light.h"
#include "cat_logic/presence.h"
#include "cat_outputs.h"
#include "cat_pairing.h"
#include "cat_reminders.h"
#include "vl53l0x_sensor.h"

enum class CatEvent { kTap, kDoubleTap, kHold, kGoodNews, kMoney };

// Runs the cat's personality in its own task. It does not depend on the network, so the cat greets
// people even while the assistant waits for Wi-Fi or for its server.
class CatController {
public:
    CatController(CatDisplay* display, CatPairing& pairing, CatReminders& reminders,
                  i2c_master_bus_handle_t sensor_bus);

    // Call once the audio service can be used.
    void Start();
    // Safe to call from any task.
    void Send(CatEvent event);
    // Money has arrived; 0 when the owner does not share how much. Safe to call from any task.
    void Celebrate(int64_t amount);
    void ApplyProfile(const CatProfile& profile);
    CatState state() const { return state_; }
    struct Climate {
        float celsius;
        float humidity;
    };
    // The room now, or nothing without a working sensor.
    std::optional<Climate> climate() const;
    // As it is now: off once its time is over.
    NightLight night_light();
    // Starts the time again. `value` must be valid. Returns false when the flash did not keep it.
    bool SetNightLight(const NightLight& value);

private:
    CatDisplay* display_;
    CatPairing& pairing_;
    CatReminders& reminders_;
    i2c_master_bus_handle_t sensor_bus_;
    QueueHandle_t events_;
    CatOutputs outputs_;
    Vl53l0xSensor distance_;
    Bme280Sensor room_;
    Presence presence_;
    CatStateMachine state_machine_;
    Conversation conversation_;
    // Until when a second double tap accepts sending the voice to outside services; 0 when not
    // asking.
    int64_t consent_until_ms_ = 0;
    // When to show the fortune after the opening effect; 0 when none is waiting.
    int64_t reveal_fortune_at_ms_ = 0;
    std::string fortune_banner_;
    std::atomic<int64_t> money_ = 0;
    // A message about a reminder that outlives the current state.
    std::string notice_;
    int64_t notice_until_ms_ = 0;
    std::string ringing_text_;
    int64_t reminders_checked_ms_ = 0;
    int64_t room_checked_ms_ = 0;
    std::string pairing_code_;
    std::atomic<CatState> state_ = CatState::kIdle;
    std::atomic<int> light_percent_ = 100;
    std::atomic<bool> profile_changed_ = false;
    CatProfile profile_;
    bool quiet_ = false;
    std::mutex night_light_mutex_;
    NightLight night_light_;
    int64_t night_light_until_ms_ = 0;
    // What the cat task shows.
    bool night_light_shown_ = false;
    int night_light_brightness_ = 0;
    std::atomic<float> celsius_ = NAN;
    std::atomic<float> humidity_ = NAN;

    void Run();
    void HandleEvent(CatEvent event, int64_t now_ms);
    void ReadDistance(int64_t now_ms);
    void ReadRoom(int64_t now_ms);
    void UpdateQuiet(int64_t now_ms);
    void ShowClimate();
    void UpdateReminders(int64_t now_ms);
    void ShowNotice(std::string text, int64_t now_ms);
    void Ring(int64_t now_ms);
    void Wave(int64_t now_ms, int duration_ms);
    int LightPercent(CatState state) const;
    void ShowRestingLight(CatState state);
    void ShowState(CatState state, int64_t now_ms);
    void RevealFortune();
    void UpdateBanner();
    void FollowConversation(int64_t now_ms);
    void StartConversation(int64_t now_ms);
};

#endif  // CAT_CONTROLLER_H
