#ifndef QUIET_HOURS_H
#define QUIET_HOURS_H

#include <string>

// `now` is the local time as YYYY-MM-DDTHH:MM, empty while it is unknown: then it is never quiet.
// `start` and `end` are HH:MM. The start belongs to the quiet hours, the end does not.
inline bool IsQuietTime(const std::string& now, const std::string& start, const std::string& end) {
    if (now.size() != 16) {
        return false;
    }
    const std::string time = now.substr(11);
    return start < end ? time >= start && time < end : time >= start || time < end;
}

#endif  // QUIET_HOURS_H
