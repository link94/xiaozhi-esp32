#include "cat_profile.h"

#include <cstdint>

int CountCharacters(const std::string& text) {
    int count = 0;
    for (size_t i = 0; i < text.size(); count++) {
        const auto lead = static_cast<uint8_t>(text[i++]);
        if (lead < 0x20 || lead == 0x7F) {
            return -1;
        }
        if (lead < 0x80) {
            continue;
        }
        int extra;
        uint32_t code;
        uint32_t smallest;
        if ((lead & 0xE0) == 0xC0) {
            extra = 1, code = lead & 0x1F, smallest = 0x80;
        } else if ((lead & 0xF0) == 0xE0) {
            extra = 2, code = lead & 0x0F, smallest = 0x800;
        } else if ((lead & 0xF8) == 0xF0) {
            extra = 3, code = lead & 0x07, smallest = 0x10000;
        } else {
            return -1;
        }
        for (; extra > 0; extra--) {
            if (i >= text.size() || (static_cast<uint8_t>(text[i]) & 0xC0) != 0x80) {
                return -1;
            }
            code = code << 6 | (static_cast<uint8_t>(text[i++]) & 0x3F);
        }
        if (code < smallest || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
            return -1;
        }
    }
    return count;
}

static bool HasLength(const std::string& text, int min, int max) {
    const int count = CountCharacters(text);
    return count >= min && count <= max;
}

static bool InRange(double value, double min, double max) { return value >= min && value <= max; }

static bool IsTime(const std::string& text) {
    if (text.size() != 5 || text[2] != ':') {
        return false;
    }
    for (int i : {0, 1, 3, 4}) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
    }
    return text.substr(0, 2) <= "23" && text.substr(3) <= "59";
}

// Only the shape "ABC-7" or "<+07>-7" with an optional daylight saving part; no spaces.
static bool IsTimezone(const std::string& text) {
    if (text.size() < 4 || text.size() > 60) {
        return false;
    }
    bool has_digit = false;
    for (char c : text) {
        if (c <= ' ' || c > '~') {
            return false;
        }
        has_digit |= c >= '0' && c <= '9';
    }
    const bool starts_with_name = (text[0] >= 'A' && text[0] <= 'Z') ||
                                  (text[0] >= 'a' && text[0] <= 'z') || text[0] == '<';
    return starts_with_name && has_digit;
}

bool IsValid(const CatProfile& profile) {
    return HasLength(profile.cat_name, 1, 20) && HasLength(profile.owner_title, 1, 20) &&
           HasLength(profile.location_name, 0, 60) &&
           profile.latitude.has_value() == profile.longitude.has_value() &&
           InRange(profile.latitude.value_or(0), -90, 90) &&
           InRange(profile.longitude.value_or(0), -180, 180) && IsTimezone(profile.timezone) &&
           InRange(profile.volume, 0, 100) && InRange(profile.screen_brightness, 5, 100) &&
           InRange(profile.led_brightness, 0, 100) && IsTime(profile.quiet_start) &&
           IsTime(profile.quiet_end) && profile.quiet_start != profile.quiet_end;
}
