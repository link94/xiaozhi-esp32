#ifndef CAT_OUTPUTS_H
#define CAT_OUTPUTS_H

#include <cstdint>

#include "led/circular_strip.h"

// The paw and the light ring. Not thread-safe: use it from the cat task only.
class CatOutputs {
public:
    CatOutputs();

    // Starts waving; a duration of 0 stops the paw.
    void Wave(int64_t now_ms, int duration_ms);
    // Moves the paw. Call every few tens of milliseconds.
    void Update(int64_t now_ms);

    // Colours are given at full scale and dimmed to the power budget here.
    void LightSolid(StripColor color);
    void LightBreathe(StripColor color);
    void LightScroll(StripColor color);

private:
    CircularStrip strip_;
    bool servo_ready_ = false;
    bool waving_ = false;
    int64_t wave_start_ms_ = 0;
    int64_t wave_end_ms_ = 0;

    void ServoPulse(int microseconds);
};

#endif  // CAT_OUTPUTS_H
