#include "cat_reminders.h"

#include <esp_log.h>

#include <algorithm>
#include <ctime>
#include <memory>
#include <utility>

#include "cat_clock.h"
#include "settings.h"

#define TAG "CatReminders"

namespace {

constexpr char kNamespace[] = "reminders";

std::string Key(size_t slot) { return "r" + std::to_string(slot); }

std::string Print(const cJSON* root) {
    std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_PrintUnformatted(root), cJSON_free);
    return text != nullptr ? text.get() : "";
}

std::string ToStored(const Reminder& reminder) {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddNumberToObject(root.get(), "id", reminder.id);
    cJSON_AddStringToObject(root.get(), "text", reminder.text.c_str());
    cJSON_AddBoolToObject(root.get(), "daily", reminder.daily);
    cJSON_AddNumberToObject(root.get(), "due", static_cast<double>(reminder.due));
    cJSON_AddBoolToObject(root.get(), "missed", reminder.missed);
    return Print(root.get());
}

bool FromStored(const std::string& json, Reminder& reminder) {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_Parse(json.c_str()), cJSON_Delete);
    const cJSON* id = cJSON_GetObjectItemCaseSensitive(root.get(), "id");
    const cJSON* text = cJSON_GetObjectItemCaseSensitive(root.get(), "text");
    const cJSON* due = cJSON_GetObjectItemCaseSensitive(root.get(), "due");
    if (!cJSON_IsNumber(id) || !cJSON_IsString(text) || !cJSON_IsNumber(due)) {
        return false;
    }
    reminder.id = id->valueint;
    reminder.text = text->valuestring;
    reminder.due = static_cast<int64_t>(due->valuedouble);
    reminder.daily = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root.get(), "daily"));
    reminder.missed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root.get(), "missed"));
    return true;
}

cJSON* ToApi(const Reminder& reminder) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "id", reminder.id);
    cJSON_AddStringToObject(root, "text", reminder.text.c_str());
    cJSON_AddStringToObject(root, "time", ReminderTime(reminder).c_str());
    cJSON_AddStringToObject(root, "repeat", reminder.daily ? "daily" : "once");
    cJSON_AddStringToObject(root, "status", ReminderStatus(reminder));
    return root;
}

// "15:00" or "15:00 30/12".
std::string ShortTime(const Reminder& reminder) {
    const std::string time = ReminderTime(reminder);
    if (reminder.daily) {
        return time;
    }
    return time.substr(11) + " " + time.substr(8, 2) + "/" + time.substr(5, 2);
}

}  // namespace

const char* ReminderErrorText(ReminderError error) {
    switch (error) {
        case ReminderError::kNoClock:
            return "Mèo chưa có giờ đúng, cần nối mạng trước";
        case ReminderError::kInvalidText:
            return "Nội dung nhắc phải có 1-100 ký tự";
        case ReminderError::kInvalidTime:
            return "Giờ nhắc không đúng dạng YYYY-MM-DDTHH:MM hoặc HH:MM";
        case ReminderError::kPast:
            return "Giờ nhắc đã qua";
        case ReminderError::kFull:
            return "Đã đủ 20 lời nhắc, hãy xóa bớt";
        case ReminderError::kStorage:
        case ReminderError::kNone:
            break;
    }
    return "Mèo không lưu được";
}

void CatReminders::Load() {
    std::lock_guard<std::mutex> lock(mutex_);
    Settings settings(kNamespace);
    for (size_t i = 0; i < slots_.size(); i++) {
        const std::string json = settings.GetString(Key(i));
        Reminder reminder;
        if (json.empty()) {
            continue;
        }
        if (!FromStored(json, reminder)) {
            ESP_LOGE(TAG, "Stored reminder %u is invalid", static_cast<unsigned>(i));
            continue;
        }
        slots_[i] = {reminder.id, json};
        list_.Restore(std::move(reminder));
    }
}

// Writes only what has changed. Returns false when the flash did not keep it.
bool CatReminders::Save() {
    saved_revision_ = list_.revision();
    const auto& items = list_.items();
    std::array<Slot, ReminderList::kMax> wanted;
    std::array<bool, ReminderList::kMax> placed = {};
    for (size_t i = 0; i < slots_.size(); i++) {
        for (size_t item = 0; item < items.size(); item++) {
            if (items[item].id == slots_[i].id) {
                wanted[i] = {items[item].id, ToStored(items[item])};
                placed[item] = true;
            }
        }
    }
    for (size_t item = 0; item < items.size(); item++) {
        if (!placed[item]) {
            const auto free = std::find_if(wanted.begin(), wanted.end(),
                                           [](const Slot& slot) { return slot.id == 0; });
            *free = {items[item].id, ToStored(items[item])};
        }
    }

    {
        Settings settings(kNamespace, true);
        for (size_t i = 0; i < slots_.size(); i++) {
            if (wanted[i].id == 0 && slots_[i].id != 0) {
                settings.EraseKey(Key(i));
            } else if (wanted[i].json != slots_[i].json) {
                settings.SetString(Key(i), wanted[i].json);
            }
        }
    }
    bool ok = true;
    Settings settings(kNamespace);
    for (size_t i = 0; i < slots_.size(); i++) {
        if (wanted[i].json != slots_[i].json && settings.GetString(Key(i)) != wanted[i].json) {
            ESP_LOGE(TAG, "Reminder %u was not stored", static_cast<unsigned>(i));
            ok = false;
        } else {
            slots_[i] = std::move(wanted[i]);
        }
    }
    return ok;
}

std::expected<cJSON*, ReminderError> CatReminders::Add(const std::string& text,
                                                       const std::string& time, bool daily,
                                                       bool confirm) {
    std::lock_guard<std::mutex> lock(mutex_);
    const ReminderError error = list_.Add(text, time, daily, cat_clock::Now());
    if (error != ReminderError::kNone) {
        return std::unexpected(error);
    }
    if (!Save()) {
        list_.Remove(list_.items().back().id);
        Save();
        return std::unexpected(ReminderError::kStorage);
    }
    const Reminder& added = list_.items().back();
    if (confirm) {
        confirmation_ = "Mèo sẽ nhắc " + ShortTime(added) + (daily ? " mỗi ngày: " : ": ") + text;
    }
    return ToApi(added);
}

bool CatReminders::Remove(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return list_.Remove(id) && Save();
}

cJSON* CatReminders::ToJson() {
    std::lock_guard<std::mutex> lock(mutex_);
    cJSON* root = cJSON_CreateObject();
    cJSON* array = cJSON_AddArrayToObject(root, "reminders");
    for (const Reminder& reminder : list_.items()) {
        cJSON_AddItemToArray(array, ToApi(reminder));
    }
    return root;
}

bool CatReminders::Update() {
    std::lock_guard<std::mutex> lock(mutex_);
    const bool sound = list_.Update(cat_clock::Now());
    if (list_.revision() != saved_revision_) {
        Save();
    }
    return sound;
}

std::string CatReminders::RingingText() {
    std::lock_guard<std::mutex> lock(mutex_);
    const Reminder* reminder = list_.Ringing();
    return reminder != nullptr ? reminder->text : "";
}

void CatReminders::Dismiss() {
    std::lock_guard<std::mutex> lock(mutex_);
    list_.Dismiss(cat_clock::Now());
}

std::string CatReminders::TakeConfirmation() {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::exchange(confirmation_, "");
}

std::string CatReminders::TakeMissed() {
    std::lock_guard<std::mutex> lock(mutex_);
    Reminder missed;
    if (!list_.TakeMissed(missed)) {
        return "";
    }
    return "Bạn đã lỡ lời nhắc: " + missed.text;
}
