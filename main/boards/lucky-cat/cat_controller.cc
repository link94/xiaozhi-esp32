#include "cat_controller.h"

#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>

#include <string>
#include <string_view>

#include "application.h"
#include "backlight.h"
#include "board.h"
#include "cat_clock.h"
#include "cat_logic/fortune.h"
#include "cat_http.h"
#include "settings.h"
#include "wifi_manager.h"

#define TAG "CatController"

#define CAT_SOUND(name)                                                              \
    extern const char name##_start[] asm("_binary_" #name "_ogg_start");             \
    extern const char name##_end[] asm("_binary_" #name "_ogg_end");                 \
    static std::string_view name() {                                                 \
        return {name##_start, static_cast<size_t>(name##_end - name##_start)};       \
    }

CAT_SOUND(cat_greeting)
CAT_SOUND(cat_happy)
CAT_SOUND(cat_fortune)
CAT_SOUND(cat_offline)
CAT_SOUND(cat_error)
CAT_SOUND(cat_reminder)

namespace {

constexpr int kTickMs = 50;
constexpr int kGreetingMs = 3600;
constexpr int kNoticeMs = 15000;
constexpr int kRingWaveMs = 3000;
constexpr int kRemindersEveryMs = 1000;
constexpr int kRoomEveryMs = 30000;
constexpr int kConsentMs = 20000;
constexpr int kFortuneEffectMs = 1800;
constexpr int kFortuneMs = kFortuneEffectMs + 10000;

// FR-016. Keep in step with server/config.example.yaml and the text in the app.
constexpr char kConsentText[] =
    "Giọng nói sẽ gửi tới Groq và Microsoft để trả lời. Đồng ý thì chạm hai lần nữa";

int64_t NowMs() { return esp_timer_get_time() / 1000; }

void PlaySound(std::string_view sound) {
    Application::GetInstance().Schedule(
        [sound]() { Application::GetInstance().PlaySound(sound); });
}

Assistant AssistantState() {
    switch (Application::GetInstance().GetDeviceState()) {
        case kDeviceStateConnecting:
            return Assistant::kConnecting;
        case kDeviceStateListening:
            return Assistant::kListening;
        case kDeviceStateSpeaking:
        case kDeviceStateNotifying:
            return Assistant::kSpeaking;
        default:
            return Assistant::kIdle;
    }
}

// Stops listening but keeps the connection for a while, so that a follow-up question still has its
// context. Nothing is sent: a "stop" would make the server transcribe the silence.
void StopListening() {
    Application::GetInstance().Schedule([]() {
        auto& app = Application::GetInstance();
        if (app.GetDeviceState() == kDeviceStateListening) {
            app.SetDeviceState(kDeviceStateIdle);
        }
    });
}

// Also cancels an answer that would arrive too late.
void GiveUp() {
    Application::GetInstance().Schedule([]() {
        auto& app = Application::GetInstance();
        const auto state = app.GetDeviceState();
        if (state == kDeviceStateListening || state == kDeviceStateSpeaking) {
            app.AbortSpeaking(kAbortReasonNone);
            app.SetDeviceState(kDeviceStateIdle);
        }
    });
}

}  // namespace

CatController::CatController(CatDisplay* display, CatPairing& pairing,
                             CatReminders& reminders, i2c_master_bus_handle_t sensor_bus)
    : display_(display),
      pairing_(pairing),
      reminders_(reminders),
      sensor_bus_(sensor_bus),
      events_(xQueueCreate(4, sizeof(CatEvent))),
      state_machine_(NowMs()) {}

void CatController::Start() {
    xTaskCreate(
        [](void* arg) {
            static_cast<CatController*>(arg)->Run();
        },
        "cat", 6144, this, 3, nullptr);
}

void CatController::Send(CatEvent event) { xQueueSend(events_, &event, 0); }

void CatController::ApplyProfile(const CatProfile& profile) {
    cat_clock::SetTimezone(profile.timezone);
    light_percent_ = profile.led_brightness;
    Application::GetInstance().Schedule(
        [volume = profile.volume, brightness = profile.screen_brightness]() {
            auto& board = Board::GetInstance();
            board.GetAudioCodec()->SetOutputVolume(volume);
            board.GetBacklight()->SetBrightness(brightness);
        });
}

void CatController::Run() {
    distance_.Start(sensor_bus_);
    room_.Start(sensor_bus_);
    ReadRoom(NowMs());
    int shown_light_percent = 100;
    ShowState(state_, NowMs());

    while (true) {
        CatEvent event;
        const bool received = xQueueReceive(events_, &event, pdMS_TO_TICKS(kTickMs)) == pdTRUE;
        const int64_t now_ms = NowMs();

        FollowConversation(now_ms);
        if (received) {
            HandleEvent(event, now_ms);
        }
        ReadDistance(now_ms);
        if (now_ms - room_checked_ms_ >= kRoomEveryMs) {
            ReadRoom(now_ms);
        }
        if (now_ms - reminders_checked_ms_ >= kRemindersEveryMs) {
            UpdateReminders(now_ms);
        }
        if (light_percent_ != shown_light_percent) {
            shown_light_percent = light_percent_;
            outputs_.SetLightBrightness(shown_light_percent);
        }
        if (std::string code = pairing_.CurrentCode(); code != pairing_code_) {
            pairing_code_ = std::move(code);
            UpdateBanner();
        }
        if (consent_until_ms_ != 0 && now_ms >= consent_until_ms_) {
            consent_until_ms_ = 0;
            UpdateBanner();
        }
        if (!pairing_code_.empty()) {
            state_machine_.KeepAwake(now_ms);
        }

        const CatState state = state_machine_.Update(now_ms);
        if (state != state_) {
            state_ = state;
            ShowState(state, now_ms);
        }
        if (state == CatState::kRinging && conversation_.state() == CatState::kListening) {
            StopListening();  // The microphone must not stay on without the listening face.
        }
        if (reveal_fortune_at_ms_ != 0 && now_ms >= reveal_fortune_at_ms_) {
            reveal_fortune_at_ms_ = 0;
            RevealFortune();
        }
        outputs_.Update(now_ms);
    }
}

void CatController::HandleEvent(CatEvent event, int64_t now_ms) {
    if (event != CatEvent::kGoodNews && state_ == CatState::kRinging) {
        state_machine_.KeepAwake(now_ms);
        reminders_.Dismiss();
        UpdateReminders(now_ms);
        return;
    }
    auto& app = Application::GetInstance();
    switch (event) {
        case CatEvent::kTap:
            if (state_machine_.OnTap(now_ms) == TapResult::kStopSpeaking) {
                app.Schedule([]() {
                    if (Application::GetInstance().GetDeviceState() == kDeviceStateSpeaking) {
                        Application::GetInstance().AbortSpeaking(kAbortReasonNone);
                    }
                });
            }
            break;
        case CatEvent::kDoubleTap:
            state_machine_.KeepAwake(now_ms);
            switch (app.GetDeviceState()) {
                case kDeviceStateIdle:
                    StartConversation(now_ms);
                    break;
                case kDeviceStateListening:
                case kDeviceStateSpeaking:
                    app.ToggleChatState();
                    break;
                case kDeviceStateConnecting:
                    break;
                default:  // No Wi-Fi yet, or the server has not answered.
                    PlaySound(cat_offline());
                    break;
            }
            break;
        case CatEvent::kHold:
            state_machine_.Show(CatState::kFortune, now_ms, kFortuneMs);
            break;
        case CatEvent::kGoodNews:
            state_machine_.Show(CatState::kHappy, now_ms, CatStateMachine::kHappyMs);
            break;
    }
}

void CatController::FollowConversation(int64_t now_ms) {
    auto& app = Application::GetInstance();
    const auto action = conversation_.Update(AssistantState(), display_->TakeSpeaker(),
                                             app.IsVoiceDetected(), now_ms);
    state_machine_.SetConversation(conversation_.state(), now_ms);
    if (conversation_.state() == CatState::kIdle || conversation_.state() == CatState::kListening) {
        display_->SetMood(Mood::kNone);
    }
    switch (action) {
        case ConversationAction::kNone:
            break;
        case ConversationAction::kMuteMicrophone:
            app.Schedule([]() {
                auto& app = Application::GetInstance();
                if (app.GetDeviceState() == kDeviceStateListening) {
                    app.GetAudioService().EnableVoiceProcessing(false);
                }
            });
            break;
        case ConversationAction::kStopListening:
            StopListening();
            break;
        case ConversationAction::kFail:
            state_machine_.Fail(now_ms);
            break;
    }
}

void CatController::StartConversation(int64_t now_ms) {
    if (!WifiManager::GetInstance().IsConnected()) {
        PlaySound(cat_offline());
        return;
    }
    if (!Settings("cat").GetBool("voice_ok")) {
        if (consent_until_ms_ == 0) {
            consent_until_ms_ = now_ms + kConsentMs;
            UpdateBanner();
            return;
        }
        Settings("cat", true).SetBool("voice_ok", true);
        consent_until_ms_ = 0;
        UpdateBanner();
    }
    Application::GetInstance().ToggleChatState();
}

void CatController::ReadDistance(int64_t now_ms) {
    int distance_mm;
    if (distance_.Read(distance_mm) && presence_.Update(distance_mm, now_ms)) {
        state_machine_.Show(CatState::kGreeting, now_ms, kGreetingMs);
    }
    if (presence_.present()) {
        state_machine_.KeepAwake(now_ms);
    }
}

void CatController::ReadRoom(int64_t now_ms) {
    room_checked_ms_ = now_ms;
    float celsius = NAN, humidity = NAN;
    room_.Read(celsius, humidity);
    celsius_ = celsius;
    humidity_ = humidity;
    ShowClimate();
}

std::optional<CatController::Climate> CatController::climate() const {
    const Climate climate{celsius_, humidity_};
    if (std::isnan(climate.celsius) || std::isnan(climate.humidity)) {
        return std::nullopt;
    }
    return climate;
}

void CatController::ShowClimate() {
    char text[32] = "";
    const auto now = climate();
    if (state_ == CatState::kIdle && now.has_value()) {
        snprintf(text, sizeof(text), "%.0f°C   %.0f%%", now->celsius, now->humidity);
    }
    display_->ShowClimate(text);
}

void CatController::UpdateReminders(int64_t now_ms) {
    reminders_checked_ms_ = now_ms;
    const bool sound = reminders_.Update();
    std::string text = reminders_.RingingText();
    state_machine_.SetRinging(!text.empty());
    if (text != ringing_text_) {
        ringing_text_ = std::move(text);
        UpdateBanner();
    }
    // The first sound comes with the ringing face, which waits for the current sentence.
    if (sound && state_ == CatState::kRinging) {
        Ring(now_ms);
    }

    if (notice_until_ms_ != 0 && now_ms >= notice_until_ms_) {
        notice_until_ms_ = 0;
        UpdateBanner();
    }
    if (std::string confirmation = reminders_.TakeConfirmation(); !confirmation.empty()) {
        ShowNotice(std::move(confirmation), now_ms);
    }
    const CatState state = state_;
    const bool free = state == CatState::kIdle || state == CatState::kHappy;
    if (notice_until_ms_ == 0 && free && (presence_.present() || state == CatState::kHappy)) {
        if (std::string missed = reminders_.TakeMissed(); !missed.empty()) {
            ShowNotice(std::move(missed), now_ms);
        }
    }
}

void CatController::ShowNotice(std::string text, int64_t now_ms) {
    notice_ = std::move(text);
    notice_until_ms_ = now_ms + kNoticeMs;
    state_machine_.Show(CatState::kHappy, now_ms, CatStateMachine::kHappyMs);
    UpdateBanner();
}

void CatController::Ring(int64_t now_ms) {
    PlaySound(cat_reminder());
    outputs_.Wave(now_ms, kRingWaveMs);
}

// The only place that decides how a state looks, moves and sounds.
void CatController::ShowState(CatState state, int64_t now_ms) {
    ESP_LOGI(TAG, "State %d", static_cast<int>(state));
    display_->ShowFace(state);
    fortune_banner_.clear();
    reveal_fortune_at_ms_ = 0;

    int wave_ms = 0;
    switch (state) {
        case CatState::kSleeping:
            outputs_.LightSolid({});
            break;
        case CatState::kIdle:
            outputs_.LightSolid({60, 40, 10});
            break;
        case CatState::kGreeting:
            wave_ms = kGreetingMs;
            outputs_.LightScroll({255, 170, 40});
            PlaySound(cat_greeting());
            break;
        case CatState::kHappy:
            outputs_.LightBreathe({255, 80, 150});
            PlaySound(cat_happy());
            break;
        case CatState::kFortune:
            wave_ms = kFortuneEffectMs;
            outputs_.LightScroll({255, 80, 150});
            fortune_banner_ = "Mèo xin quẻ cho bạn nhé...";
            reveal_fortune_at_ms_ = now_ms + kFortuneEffectMs;
            PlaySound(cat_fortune());
            break;
        case CatState::kListening:
            outputs_.LightSolid({0, 200, 255});
            break;
        case CatState::kThinking:
            outputs_.LightScroll({140, 100, 255});
            break;
        case CatState::kSpeaking:
            outputs_.LightBreathe({0, 200, 255});
            break;
        case CatState::kRinging:
            wave_ms = kRingWaveMs;
            outputs_.LightBreathe({255, 120, 0});
            PlaySound(cat_reminder());
            break;
        case CatState::kCelebrating:
            wave_ms = 5000;
            outputs_.LightScroll({255, 200, 0});
            break;
        case CatState::kError:
            outputs_.LightSolid({255, 0, 0});
            PlaySound(cat_error());
            GiveUp();
            break;
    }
    outputs_.Wave(now_ms, wave_ms);
    UpdateBanner();
    ShowClimate();
}

void CatController::RevealFortune() {
    Settings settings("cat", true);
    const DailyFortune saved{static_cast<int>(settings.GetInt("fortune_id")),
                             settings.GetString("fortune_date")};
    const DailyFortune daily = DrawFortune(saved, cat_clock::Today(), esp_random());
    if (daily.id != saved.id || daily.date != saved.date) {
        settings.SetInt("fortune_id", daily.id);
        settings.SetString("fortune_date", daily.date);
    }

    const Fortune& fortune = *FindFortune(daily.id);
    fortune_banner_ = FortuneCaption(fortune);
    UpdateBanner();
    const uint32_t rgb = fortune.color.rgb;
    outputs_.LightSolid({static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8),
                         static_cast<uint8_t>(rgb)});
}

void CatController::UpdateBanner() {
    if (consent_until_ms_ != 0) {  // First: nobody may accept a question they cannot see.
        display_->ShowBanner(kConsentText);
    } else if (!pairing_code_.empty()) {
        display_->ShowBanner("Mã ghép đôi: " + pairing_code_ + "\n" +
                                 WifiManager::GetInstance().GetIpAddress() + ":" +
                                 std::to_string(CatHttp::kPort),
                             /*is_private=*/true);
    } else if (state_ == CatState::kRinging && !ringing_text_.empty()) {
        display_->ShowBanner(ringing_text_);
    } else if (notice_until_ms_ != 0) {
        display_->ShowBanner(notice_);
    } else if (!fortune_banner_.empty()) {
        display_->ShowBanner(fortune_banner_);
    } else {
        display_->HideBanner();
    }
}
