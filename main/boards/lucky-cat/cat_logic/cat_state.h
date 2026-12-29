#ifndef CAT_STATE_H
#define CAT_STATE_H

#include <cstdint>

enum class CatState {
    kSleeping,
    kIdle,
    kGreeting,
    kHappy,
    kFortune,
    kListening,
    kThinking,
    kSpeaking,
    kRinging,
    kCelebrating,
    kError,
};

// The name used in the phone API.
const char* CatStateName(CatState state);

enum class TapResult { kNone, kHappy, kStopSpeaking, kStopRinging };

// Decides what the cat is doing. Plain C++ so it can be tested on a PC; the caller supplies the
// time in milliseconds. Priority: ringing > conversation > reactions > greeting > idle > sleeping.
class CatStateMachine {
public:
    static constexpr int64_t kSleepAfterMs = 10 * 60 * 1000;
    static constexpr int64_t kThinkingTimeoutMs = 10 * 1000;
    static constexpr int64_t kErrorMs = 3000;
    static constexpr int64_t kHappyMs = 2000;

    explicit CatStateMachine(int64_t now_ms) : last_activity_ms_(now_ms) {}

    // Someone is in front of the cat or is interacting with it: wake up / stay awake.
    void KeepAwake(int64_t now_ms) { last_activity_ms_ = now_ms; }

    // Shows a short reaction. Returns false when something more important is going on.
    bool Show(CatState reaction, int64_t now_ms, int64_t duration_ms);

    // Mirrors the voice assistant: kListening, kThinking, kSpeaking, or kIdle when there is no
    // conversation. Safe to call on every tick.
    void SetConversation(CatState conversation, int64_t now_ms);

    // Ends the current conversation with the error face.
    void Fail(int64_t now_ms);

    // Safe to call on every tick.
    void SetRinging(bool ringing) { ringing_ = ringing; }

    TapResult OnTap(int64_t now_ms);

    // Expires timed states and returns the current one.
    CatState Update(int64_t now_ms);

private:
    int64_t last_activity_ms_;
    CatState reaction_ = CatState::kIdle;
    int64_t reaction_until_ms_ = 0;
    CatState conversation_ = CatState::kIdle;
    int64_t conversation_since_ms_ = 0;
    bool conversation_timed_out_ = false;
    bool ringing_ = false;

    bool InConversation() const {
        return conversation_ != CatState::kIdle && !conversation_timed_out_;
    }
};

#endif  // CAT_STATE_H
