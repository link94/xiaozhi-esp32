#include "presence.h"

bool Presence::Update(int distance_mm, int64_t now_ms) {
    if (distance_mm < 0) {
        return false;
    }
    if (distance_mm > (present_ ? kLeaveMm : kNearMm)) {
        near_since_ms_ = -1;
        present_ = false;
        return false;
    }
    if (near_since_ms_ < 0) {
        near_since_ms_ = now_ms;
    }
    if (!present_ && now_ms - near_since_ms_ < kSettleMs) {
        return false;
    }

    const bool arrived = !present_;
    // The front counts as empty from the last confirmed presence until this approach began.
    const bool greet =
        arrived && (!ever_present_ || near_since_ms_ - last_present_ms_ >= kGreetAgainAfterMs);
    present_ = true;
    ever_present_ = true;
    last_present_ms_ = now_ms;
    return greet;
}
