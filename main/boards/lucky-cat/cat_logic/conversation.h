#ifndef CONVERSATION_H
#define CONVERSATION_H

#include <cstdint>

#include "cat_state.h"

// What the voice assistant reports about itself.
enum class Assistant { kIdle, kConnecting, kListening, kSpeaking };

// The last text the assistant put on the display since the previous update.
enum class Speaker { kNone, kUser, kAssistant };

enum class ConversationAction {
    kNone,
    // The question has been understood: the microphone must not stay on without the listening face.
    kMuteMicrophone,
    // Nobody said anything.
    kStopListening,
    // The server cannot be reached, or it heard a question and does not answer.
    kFail,
};

// Turns the assistant's states into the cat's. The assistant reports "speaking" as soon as it has
// the question, long before the answer, and never stops listening by itself.
class Conversation {
public:
    static constexpr int64_t kSilenceMs = 5000;
    static constexpr int64_t kNoAnswerMs = 10000;
    // Shorter sounds are noise, not a question.
    static constexpr int64_t kSpeechMs = 500;

    ConversationAction Update(Assistant assistant, Speaker speaker, bool voice, int64_t now_ms);

    // kListening, kThinking, kSpeaking, or kIdle when there is no conversation.
    CatState state() const { return state_; }

private:
    CatState state_ = CatState::kIdle;
    Assistant assistant_ = Assistant::kIdle;
    bool waiting_for_answer_ = false;
    int64_t speech_ms_ = 0;
    int64_t last_voice_ms_ = 0;
    int64_t last_update_ms_ = 0;
};

#endif  // CONVERSATION_H
