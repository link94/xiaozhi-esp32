#ifndef FORTUNE_H
#define FORTUNE_H

#include <cstdint>
#include <string>

struct LuckyColor {
    const char* name;
    uint32_t rgb;
};

struct Fortune {
    int id;
    const char* text;
    LuckyColor color;
    int number;
};

// The fortune of the day as stored on the cat. The date is empty when it was drawn before the
// cat knew the time.
struct DailyFortune {
    int id = 0;
    std::string date;
};

// Returns nullptr for an unknown id.
const Fortune* FindFortune(int id);

// What the display shows: colour, number and wish.
std::string FortuneCaption(const Fortune& fortune);

// Returns the saved fortune for the same day and a different one for a new day. Pass an empty
// `today` while the time is unknown: the saved fortune is then kept.
DailyFortune DrawFortune(const DailyFortune& saved, const std::string& today, uint32_t random);

#endif  // FORTUNE_H
