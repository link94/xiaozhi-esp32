#include "conversation.h"

ConversationAction Conversation::Update(Assistant assistant, Speaker speaker, bool voice,
                                        int64_t now_ms) {
    const int64_t elapsed_ms = now_ms - last_update_ms_;
    last_update_ms_ = now_ms;
    const Assistant previous = assistant_;
    assistant_ = assistant;

    if (assistant != previous && assistant != Assistant::kSpeaking) {
        waiting_for_answer_ = false;
        speech_ms_ = 0;
        last_voice_ms_ = now_ms;
    }
    if (assistant == Assistant::kIdle) {
        state_ = CatState::kIdle;
        return previous == Assistant::kConnecting ? ConversationAction::kFail
                                                  : ConversationAction::kNone;
    }
    if (assistant == Assistant::kConnecting) {
        state_ = CatState::kThinking;
        return ConversationAction::kNone;
    }

    const bool was_waiting = waiting_for_answer_;
    if (speaker != Speaker::kNone) {
        waiting_for_answer_ = speaker == Speaker::kUser;
    }
    if (assistant == Assistant::kSpeaking) {
        state_ = waiting_for_answer_ ? CatState::kThinking : CatState::kSpeaking;
        return ConversationAction::kNone;
    }

    if (waiting_for_answer_) {
        state_ = CatState::kThinking;
        return was_waiting ? ConversationAction::kNone : ConversationAction::kMuteMicrophone;
    }
    state_ = CatState::kListening;
    if (voice) {
        speech_ms_ += assistant == previous ? elapsed_ms : 0;
        last_voice_ms_ = now_ms;
    }
    const int64_t silence_ms = now_ms - last_voice_ms_;
    if (speech_ms_ >= kSpeechMs) {
        return silence_ms >= kNoAnswerMs ? ConversationAction::kFail : ConversationAction::kNone;
    }
    return silence_ms >= kSilenceMs ? ConversationAction::kStopListening
                                    : ConversationAction::kNone;
}
