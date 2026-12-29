#include "cat_outputs.h"

#include <driver/ledc.h>
#include <esp_log.h>

#include <algorithm>
#include <cmath>

#include "config.h"

#define TAG "CatOutputs"

namespace {

// The 5 V supply is sized for the ring at 30 %, see hardware.md. Do not raise.
constexpr int kMaxBrightnessPercent = 30;

// Timer and channel 0 belong to the display backlight.
constexpr auto kServoTimer = LEDC_TIMER_1;
constexpr auto kServoChannel = LEDC_CHANNEL_1;
constexpr int kServoHz = 50;
constexpr int kServoBits = 14;

// Calibrate for the assembled arm: the pulse must never push the paw against the shell.
constexpr int kPawRestUs = 1200;
constexpr int kPawTopUs = 1800;
constexpr int kWavePeriodMs = 900;

}  // namespace

CatOutputs::CatOutputs() : strip_(LED_STRIP_GPIO, LED_STRIP_COUNT) {
    ledc_timer_config_t timer = {};
    timer.speed_mode = LEDC_LOW_SPEED_MODE;
    timer.duty_resolution = static_cast<ledc_timer_bit_t>(kServoBits);
    timer.timer_num = kServoTimer;
    timer.freq_hz = kServoHz;
    timer.clk_cfg = LEDC_AUTO_CLK;

    ledc_channel_config_t channel = {};
    channel.gpio_num = SERVO_GPIO;
    channel.speed_mode = LEDC_LOW_SPEED_MODE;
    channel.channel = kServoChannel;
    channel.timer_sel = kServoTimer;

    servo_ready_ = ledc_timer_config(&timer) == ESP_OK && ledc_channel_config(&channel) == ESP_OK;
    if (!servo_ready_) {
        ESP_LOGE(TAG, "Servo PWM failed to start, the paw is disabled");
    }
}

void CatOutputs::ServoPulse(int microseconds) {
    const uint32_t duty = static_cast<uint32_t>(microseconds) * (1 << kServoBits) * kServoHz / 1000000;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, kServoChannel, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, kServoChannel);
}

void CatOutputs::Wave(int64_t now_ms, int duration_ms) {
    if (!servo_ready_) {
        return;
    }
    // Finish on a whole period, where the paw is back at rest.
    const int periods = (duration_ms + kWavePeriodMs - 1) / kWavePeriodMs;
    if (periods == 0) {
        if (waving_) {
            wave_end_ms_ = now_ms;
        }
        return;
    }
    if (!waving_) {
        wave_start_ms_ = now_ms;
        waving_ = true;
    }
    const int64_t elapsed = now_ms - wave_start_ms_;
    wave_end_ms_ = now_ms + periods * kWavePeriodMs - elapsed % kWavePeriodMs;
}

void CatOutputs::Update(int64_t now_ms) {
    if (!waving_) {
        return;
    }
    if (now_ms >= wave_end_ms_) {
        // Without pulses the servo stops pushing, even when something holds the paw.
        waving_ = false;
        ledc_stop(LEDC_LOW_SPEED_MODE, kServoChannel, 0);
        return;
    }
    const float phase =
        static_cast<float>((now_ms - wave_start_ms_) % kWavePeriodMs) / kWavePeriodMs;
    const float height = (1.0f - std::cos(phase * 2.0f * static_cast<float>(M_PI))) / 2.0f;
    ServoPulse(kPawRestUs + static_cast<int>(height * (kPawTopUs - kPawRestUs)));
}

void CatOutputs::LightSolid(StripColor color) { ShowLight(Light::kSolid, color); }

void CatOutputs::LightBreathe(StripColor color) { ShowLight(Light::kBreathe, color); }

void CatOutputs::LightScroll(StripColor color) { ShowLight(Light::kScroll, color); }

void CatOutputs::SetLightBrightness(int percent) {
    if (percent == light_percent_) {
        return;
    }
    light_percent_ = percent;
    ShowLight(light_, light_color_);
}

void CatOutputs::ShowLight(Light light, StripColor color) {
    light_ = light;
    light_color_ = color;
    const auto scale = [this](uint8_t value) {
        const int dimmed = value * kMaxBrightnessPercent * light_percent_ / 10000;
        // A dim light must not round to off.
        return static_cast<uint8_t>(value > 0 && light_percent_ > 0 ? std::max(dimmed, 1) : 0);
    };
    const StripColor dimmed = {scale(color.red), scale(color.green), scale(color.blue)};
    switch (light) {
        case Light::kSolid:
            strip_.SetAllColor(dimmed);
            break;
        case Light::kBreathe:
            strip_.Breathe({}, dimmed, 40);
            break;
        case Light::kScroll:
            strip_.Scroll({}, dimmed, 4, 80);
            break;
    }
}
