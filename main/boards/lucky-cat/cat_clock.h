#ifndef CAT_CLOCK_H
#define CAT_CLOCK_H

#include <cstdint>
#include <string>

// Local time from the internet. The assistant only sets the clock from its own server, but the
// cat needs the date even when that server is down.
namespace cat_clock {

void SetTimezone(const std::string& timezone);

// Keeps trying in the background until there is a connection. Call after the network has started.
void StartSync();

// Seconds since 1970, or 0 while the time is unknown.
int64_t Now();

// Local time as YYYY-MM-DDTHH:MM, or an empty string while the time is unknown.
std::string NowText();

// Today as YYYY-MM-DD, or an empty string while the time is unknown.
std::string Today();

}  // namespace cat_clock

#endif  // CAT_CLOCK_H
