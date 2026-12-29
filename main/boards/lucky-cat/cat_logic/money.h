#ifndef MONEY_H
#define MONEY_H

#include <cstdint>
#include <string>

// Anything above is a mistake; it also has to fit on the display.
constexpr int64_t kMaxMoney = 1'000'000'000'000;

// "500.000 đ"
inline std::string FormatMoney(int64_t dong) {
    std::string text = std::to_string(dong);
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) {
        text.insert(i, ".");
    }
    return text + " đ";
}

#endif  // MONEY_H
