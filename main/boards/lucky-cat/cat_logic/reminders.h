#ifndef REMINDERS_H
#define REMINDERS_H

#include <cstdint>
#include <string>
#include <vector>

struct Reminder {
    int id = 0;
    std::string text;
    bool daily = false;
    // When to ring next, in seconds since 1970.
    // shortcut: a daily reminder follows a new timezone only after it has rung once more; compute
    // this from HH:MM when the app can change the timezone.
    int64_t due = 0;
    // Nobody reacted to the last ring, and the owner has not been told yet.
    bool missed = false;

    // Not stored: when it started ringing, 0 when silent.
    int64_t ringing_since = 0;
};

enum class ReminderError { kNone, kNoClock, kInvalidText, kInvalidTime, kPast, kFull, kStorage };

// The time in the phone API: "HH:MM" for a daily reminder, otherwise "YYYY-MM-DDTHH:MM".
std::string ReminderTime(const Reminder& reminder);
const char* ReminderStatus(const Reminder& reminder);

// Decides when reminders ring. Plain C++ so it can be tested on a PC; the caller supplies the time
// in seconds since 1970, or 0 while the time is unknown.
class ReminderList {
public:
    static constexpr size_t kMax = 20;
    static constexpr int kMaxText = 100;
    static constexpr int kRings = 5;
    static constexpr int64_t kRingEverySeconds = 60;
    // After a power cut a reminder still rings when it is at most this late.
    static constexpr int64_t kMaxLateSeconds = 5 * 60;

    // Puts back a stored reminder.
    void Restore(Reminder reminder);
    // On success the new reminder is the last of items().
    ReminderError Add(const std::string& text, const std::string& time, bool daily, int64_t now);
    bool Remove(int id);
    const std::vector<Reminder>& items() const { return items_; }

    // Call about once a second. Returns true when the reminder sound has to play.
    bool Update(int64_t now);
    // The reminder to show while ringing, or nullptr. Others that ring too wait behind it.
    const Reminder* Ringing() const;
    // The owner has seen Ringing().
    void Dismiss(int64_t now);
    // The next missed reminder to tell the owner about, once. Returns false when there is none.
    bool TakeMissed(Reminder& reminder);

    // Changes whenever something that must be stored has changed.
    int revision() const { return revision_; }

private:
    std::vector<Reminder> items_;
    int last_id_ = 0;
    int revision_ = 0;
    int sounded_id_ = 0;
    int64_t sounded_at_ = 0;

    void Finish(Reminder& reminder, bool missed, int64_t now);
};

#endif  // REMINDERS_H
