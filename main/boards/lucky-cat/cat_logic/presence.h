#ifndef CAT_PRESENCE_H
#define CAT_PRESENCE_H

#include <cstdint>

// Turns distance samples into "someone sat down in front of the cat". Plain C++, no ESP-IDF.
class Presence {
public:
    static constexpr int kNearMm = 1000;
    // Leaving needs a slightly larger distance, so a person at exactly 1 m does not flicker.
    static constexpr int kLeaveMm = 1150;
    static constexpr int64_t kSettleMs = 1000;
    static constexpr int64_t kGreetAgainAfterMs = 5 * 60 * 1000;
    static constexpr int kSensorError = -1;

    // Feed one sample; kSensorError samples are ignored. Returns true when the cat should greet.
    bool Update(int distance_mm, int64_t now_ms);

    bool present() const { return present_; }

private:
    bool present_ = false;
    bool ever_present_ = false;
    int64_t near_since_ms_ = -1;
    int64_t last_present_ms_ = 0;
};

#endif  // CAT_PRESENCE_H
