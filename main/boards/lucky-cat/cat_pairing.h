#ifndef CAT_PAIRING_H
#define CAT_PAIRING_H

#include <mutex>
#include <string>

#include "cat_logic/pairing_code.h"

// Pairs phones with the code on the display. Only a hash of each token is stored. Thread-safe.
class CatPairing {
public:
    void ShowNewCode();
    // The code to display, or an empty string.
    std::string CurrentCode();

    // Returns the phone's token, or an empty string when the code is wrong or has expired.
    std::string Pair(const std::string& code, const std::string& phone_name);
    bool IsTokenValid(const std::string& token);

private:
    std::mutex mutex_;
    PairingCode code_;
};

#endif  // CAT_PAIRING_H
