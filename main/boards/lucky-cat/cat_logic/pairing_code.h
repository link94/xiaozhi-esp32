#ifndef PAIRING_CODE_H
#define PAIRING_CODE_H

#include <cstdint>
#include <string>

// A pairing code that works once, for two minutes, and is cancelled after five wrong guesses.
class PairingCode {
public:
    static constexpr int64_t kLifetimeMs = 2 * 60 * 1000;
    static constexpr int kMaxWrongGuesses = 5;

    void Start(const std::string& code, int64_t now_ms) {
        code_ = code;
        expires_at_ms_ = now_ms + kLifetimeMs;
        wrong_guesses_ = 0;
    }

    // Empty when there is no usable code.
    std::string Current(int64_t now_ms) {
        if (now_ms >= expires_at_ms_) {
            code_.clear();
        }
        return code_;
    }

    bool Use(const std::string& guess, int64_t now_ms) {
        const std::string code = Current(now_ms);
        if (code.empty()) {
            return false;
        }
        const bool correct = guess == code;
        if (correct || ++wrong_guesses_ >= kMaxWrongGuesses) {
            code_.clear();
        }
        return correct;
    }

private:
    std::string code_;
    int64_t expires_at_ms_ = 0;
    int wrong_guesses_ = 0;
};

#endif  // PAIRING_CODE_H
