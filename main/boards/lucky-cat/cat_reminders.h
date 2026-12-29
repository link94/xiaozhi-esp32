#ifndef CAT_REMINDERS_H
#define CAT_REMINDERS_H

#include <cJSON.h>

#include <array>
#include <expected>
#include <mutex>
#include <string>

#include "cat_logic/reminders.h"

// The reminders with their storage and the clock. Safe to use from any task.
class CatReminders {
public:
    // Call once the flash storage is ready.
    void Load();

    // Returns the stored reminder as JSON, which the caller must delete. `confirm` also shows it
    // on the cat, for reminders that were not added by talking to it.
    std::expected<cJSON*, ReminderError> Add(const std::string& text, const std::string& time,
                                             bool daily, bool confirm);
    bool Remove(int id);
    // {"reminders": [...]}; the caller must delete it.
    cJSON* ToJson();

    // For the cat task. Returns true when the reminder sound has to play.
    bool Update();
    // Empty when nothing rings.
    std::string RingingText();
    void Dismiss();
    // Texts to show once, or an empty string.
    std::string TakeConfirmation();
    std::string TakeMissed();

private:
    std::mutex mutex_;
    ReminderList list_;
    int saved_revision_ = 0;
    std::string confirmation_;
    // What the flash holds. Each reminder has its own key, because NVS limits a string to about
    // 4000 bytes.
    struct Slot {
        int id = 0;
        std::string json;
    };
    std::array<Slot, ReminderList::kMax> slots_;

    bool Save();
};

const char* ReminderErrorText(ReminderError error);

#endif  // CAT_REMINDERS_H
