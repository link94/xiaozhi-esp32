#ifndef CAT_PROFILE_H
#define CAT_PROFILE_H

#include <optional>
#include <string>

// The settings a phone can change. Limits are in data-model.md.
struct CatProfile {
    std::string cat_name = "Mèo Thần Tài";
    std::string owner_title = "bạn";
    std::string location_name;
    std::optional<double> latitude;
    std::optional<double> longitude;
    std::string timezone = "ICT-7";
    int volume = 60;
    int screen_brightness = 70;
    int led_brightness = 70;
    bool quiet_enabled = false;
    std::string quiet_start = "22:00";
    std::string quiet_end = "07:00";
};

// Number of characters, or -1 when the text is not valid UTF-8 or has control characters.
int CountCharacters(const std::string& text);

bool IsValid(const CatProfile& profile);

#endif  // CAT_PROFILE_H
