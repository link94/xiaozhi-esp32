#include "cat_state.h"

const char* CatStateName(CatState state) {
    switch (state) {
        case CatState::kSleeping:
            return "sleeping";
        case CatState::kIdle:
            return "idle";
        case CatState::kGreeting:
            return "greeting";
        case CatState::kHappy:
            return "happy";
        case CatState::kFortune:
            return "fortune";
        case CatState::kListening:
            return "listening";
        case CatState::kThinking:
            return "thinking";
        case CatState::kSpeaking:
            return "speaking";
        case CatState::kRinging:
            return "ringing";
        case CatState::kCelebrating:
            return "celebrating";
        case CatState::kError:
            return "error";
    }
    return "idle";
}

bool CatStateMachine::Show(CatState reaction, int64_t now_ms, int64_t duration_ms) {
    const CatState current = Update(now_ms);
    if (current == CatState::kRinging || InConversation()) {
        return false;
    }
    if (reaction == CatState::kGreeting && reaction_ != CatState::kIdle) {
        return false;
    }
    KeepAwake(now_ms);
    reaction_ = reaction;
    reaction_until_ms_ = now_ms + duration_ms;
    return true;
}

void CatStateMachine::SetConversation(CatState conversation, int64_t now_ms) {
    if (conversation == conversation_) {
        return;
    }
    conversation_ = conversation;
    conversation_since_ms_ = now_ms;
    conversation_timed_out_ = false;
    KeepAwake(now_ms);
    if (conversation != CatState::kIdle) {
        reaction_ = CatState::kIdle;
    }
}

void CatStateMachine::Fail(int64_t now_ms) {
    // Stays timed out until the voice assistant reports a different state.
    conversation_timed_out_ = true;
    reaction_ = CatState::kError;
    reaction_until_ms_ = now_ms + kErrorMs;
    KeepAwake(now_ms);
}

TapResult CatStateMachine::OnTap(int64_t now_ms) {
    const CatState current = Update(now_ms);
    KeepAwake(now_ms);
    if (current == CatState::kRinging) {
        ringing_ = false;
        return TapResult::kStopRinging;
    }
    if (current == CatState::kSpeaking) {
        return TapResult::kStopSpeaking;
    }
    return Show(CatState::kHappy, now_ms, kHappyMs) ? TapResult::kHappy : TapResult::kNone;
}

CatState CatStateMachine::Update(int64_t now_ms) {
    if (conversation_ == CatState::kThinking && !conversation_timed_out_ &&
        now_ms - conversation_since_ms_ >= kThinkingTimeoutMs) {
        Fail(now_ms);
    }
    if (reaction_ != CatState::kIdle && now_ms >= reaction_until_ms_) {
        reaction_ = CatState::kIdle;
    }

    // A reminder waits for the current sentence to finish.
    if (ringing_ && !(InConversation() && conversation_ == CatState::kSpeaking)) {
        KeepAwake(now_ms);
        return CatState::kRinging;
    }
    if (InConversation()) {
        KeepAwake(now_ms);
        return conversation_;
    }
    if (reaction_ != CatState::kIdle) {
        return reaction_;
    }
    return now_ms - last_activity_ms_ >= kSleepAfterMs ? CatState::kSleeping : CatState::kIdle;
}
