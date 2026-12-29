#include "reminders.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "cat_profile.h"

namespace {

tm LocalTime(int64_t seconds) {
    const time_t time = seconds;
    tm local = {};
#ifdef _WIN32  // the PC tests
    localtime_s(&local, &time);
#else
    localtime_r(&time, &local);
#endif
    return local;
}

// The first HH:MM after `now`.
int64_t NextDaily(int hour, int minute, int64_t now) {
    tm local = LocalTime(now);
    local.tm_hour = hour;
    local.tm_min = minute;
    local.tm_sec = 0;
    local.tm_isdst = -1;
    tm tomorrow = local;
    const int64_t today = mktime(&local);
    if (today > now) {
        return today;
    }
    tomorrow.tm_mday++;
    return mktime(&tomorrow);
}

// Two digits, or -1.
int TwoDigits(const std::string& text, size_t at) {
    const char a = text[at], b = text[at + 1];
    return a >= '0' && a <= '9' && b >= '0' && b <= '9' ? (a - '0') * 10 + b - '0' : -1;
}

// Returns -1 when the text is not a time in the expected format.
int64_t ParseTime(const std::string& text, bool daily, int64_t now) {
    const size_t clock = daily ? 0 : 11;
    if (text.size() != clock + 5 || text[clock + 2] != ':') {
        return -1;
    }
    const int hour = TwoDigits(text, clock);
    const int minute = TwoDigits(text, clock + 3);
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        return -1;
    }
    if (daily) {
        return NextDaily(hour, minute, now);
    }
    const int century = TwoDigits(text, 0), year = TwoDigits(text, 2);
    const int month = TwoDigits(text, 5), day = TwoDigits(text, 8);
    if (century < 0 || year < 0 || month < 1 || day < 1 || text[4] != '-' || text[7] != '-' ||
        text[10] != 'T') {
        return -1;
    }
    tm local = {};
    local.tm_year = century * 100 + year - 1900;
    local.tm_mon = month - 1;
    local.tm_mday = day;
    local.tm_hour = hour;
    local.tm_min = minute;
    local.tm_isdst = -1;
    const int64_t due = mktime(&local);
    // mktime turns 31 February into a day in March.
    return local.tm_mon == month - 1 && local.tm_mday == day ? due : -1;
}

}  // namespace

std::string ReminderTime(const Reminder& reminder) {
    const tm local = LocalTime(reminder.due);
    char text[32];
    strftime(text, sizeof(text), reminder.daily ? "%H:%M" : "%Y-%m-%dT%H:%M", &local);
    return text;
}

const char* ReminderStatus(const Reminder& reminder) {
    return reminder.ringing_since != 0 ? "ringing" : reminder.missed ? "missed" : "pending";
}

void ReminderList::Restore(Reminder reminder) {
    last_id_ = std::max(last_id_, reminder.id);
    items_.push_back(std::move(reminder));
}

ReminderError ReminderList::Add(const std::string& text, const std::string& time, bool daily,
                                int64_t now) {
    if (now == 0) {
        return ReminderError::kNoClock;
    }
    const int length = CountCharacters(text);
    if (length < 1 || length > kMaxText || text.find_first_not_of(' ') == std::string::npos) {
        return ReminderError::kInvalidText;
    }
    const int64_t due = ParseTime(time, daily, now);
    if (due < 0) {
        return ReminderError::kInvalidTime;
    }
    if (due <= now) {
        return ReminderError::kPast;
    }
    if (items_.size() >= kMax) {
        return ReminderError::kFull;
    }
    Reminder reminder;
    reminder.id = ++last_id_;
    reminder.text = text;
    reminder.daily = daily;
    reminder.due = due;
    items_.push_back(std::move(reminder));
    revision_++;
    return ReminderError::kNone;
}

bool ReminderList::Remove(int id) {
    const auto it = std::find_if(items_.begin(), items_.end(),
                                 [id](const Reminder& reminder) { return reminder.id == id; });
    if (it == items_.end()) {
        return false;
    }
    items_.erase(it);
    revision_++;
    return true;
}

// `reminder` may be gone afterwards.
void ReminderList::Finish(Reminder& reminder, bool missed, int64_t now) {
    if (!reminder.daily && !missed) {
        Remove(reminder.id);
        return;
    }
    reminder.ringing_since = 0;
    reminder.missed = missed;
    if (reminder.daily) {
        const tm local = LocalTime(reminder.due);
        reminder.due = NextDaily(local.tm_hour, local.tm_min, now);
    }
    revision_++;
}

bool ReminderList::Update(int64_t now) {
    if (now == 0) {
        return false;
    }
    for (Reminder& reminder : items_) {
        if (reminder.ringing_since != 0) {
            if (now - reminder.ringing_since >= kRings * kRingEverySeconds) {
                Finish(reminder, /*missed=*/true, now);
            }
        } else if (now >= reminder.due && (reminder.daily || !reminder.missed)) {
            if (now - reminder.due > kMaxLateSeconds) {
                Finish(reminder, /*missed=*/true, now);
            } else {
                reminder.ringing_since = now;
            }
        }
    }

    const Reminder* ringing = Ringing();
    if (ringing == nullptr) {
        sounded_id_ = 0;
        return false;
    }
    if (ringing->id == sounded_id_ && now - sounded_at_ < kRingEverySeconds) {
        return false;
    }
    sounded_id_ = ringing->id;
    sounded_at_ = now;
    return true;
}

const Reminder* ReminderList::Ringing() const {
    for (const Reminder& reminder : items_) {
        if (reminder.ringing_since != 0) {
            return &reminder;
        }
    }
    return nullptr;
}

void ReminderList::Dismiss(int64_t now) {
    for (Reminder& reminder : items_) {
        if (reminder.ringing_since != 0) {
            Finish(reminder, /*missed=*/false, now);
            return;
        }
    }
}

bool ReminderList::TakeMissed(Reminder& reminder) {
    for (Reminder& item : items_) {
        if (item.missed && item.ringing_since == 0) {
            reminder = item;
            if (item.daily) {
                item.missed = false;
                revision_++;
            } else {
                Remove(item.id);
            }
            return true;
        }
    }
    return false;
}
