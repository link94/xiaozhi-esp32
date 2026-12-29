#ifndef CAT_CLOCK_H
#define CAT_CLOCK_H

#include <string>

// Local time from the internet. The assistant only sets the clock from its own server, but the
// cat needs the date even when that server is down.
namespace cat_clock {

void SetTimezone(const std::string& timezone);

// Keeps trying in the background until there is a connection. Call after the network has started.
void StartSync();

// Today as YYYY-MM-DD, or an empty string while the time is unknown.
std::string Today();

}  // namespace cat_clock

#endif  // CAT_CLOCK_H
