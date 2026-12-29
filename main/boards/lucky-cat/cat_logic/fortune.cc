#include "fortune.h"

#include <iterator>

#include "fortune_data.h"

using fortune_data::kFortunes;

const Fortune* FindFortune(int id) {
    for (const auto& fortune : kFortunes) {
        if (fortune.id == id) {
            return &fortune;
        }
    }
    return nullptr;
}

std::string FortuneCaption(const Fortune& fortune) {
    return std::string("Màu ") + fortune.color.name + ", số " + std::to_string(fortune.number) +
           "\n" + fortune.text;
}

DailyFortune DrawFortune(const DailyFortune& saved, const std::string& today, uint32_t random) {
    const Fortune* previous = FindFortune(saved.id);
    if (previous != nullptr) {
        if (today.empty() || saved.date == today) {
            return saved;
        }
        if (saved.date.empty()) {
            // shortcut: an undated fortune counts as today's, so it can repeat once on a later
            // day; add a battery-backed clock if that matters.
            return {saved.id, today};
        }
    }

    // Leave the previous fortune out of the draw by stepping over it.
    const uint32_t count = std::size(kFortunes) - (previous != nullptr ? 1 : 0);
    const Fortune* drawn = &kFortunes[random % count];
    if (previous != nullptr && drawn >= previous) {
        drawn++;
    }
    return {drawn->id, today};
}
