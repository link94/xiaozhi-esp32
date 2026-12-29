#include "cat_tools.h"

#include <cmath>

#include "cat_clock.h"
#include "cat_logic/weather.h"
#include "cat_profile_json.h"
#include "cat_storage.h"
#include "mcp_server.h"
#include "weather_client.h"

static double OneDecimal(double value) { return std::round(value * 10) / 10; }

void RegisterCatTools(CatController& cat, CatDisplay& display, CatReminders& reminders) {
    auto& server = McpServer::GetInstance();
    server.AddTool(
        "self.cat.get_names",
        "Returns the cat's own name and how the cat must address its owner. Call it once before "
        "the first answer of a conversation.",
        PropertyList(), [](const PropertyList&) -> ToolResult {
            const CatProfile profile = cat_storage::LoadProfile();
            cJSON* names = cJSON_CreateObject();
            cJSON_AddStringToObject(names, "cat", profile.cat_name.c_str());
            cJSON_AddStringToObject(names, "owner", profile.owner_title.c_str());
            return names;
        });

    server.AddTool("self.room.get_climate",
                   "Returns the temperature (Celsius) and humidity (%) in the room now.",
                   PropertyList(), [&cat](const PropertyList&) -> ToolResult {
                       const auto climate = cat.climate();
                       if (!climate.has_value()) {
                           return std::unexpected("Cảm biến nhiệt độ của mèo không hoạt động");
                       }
                       cJSON* root = cJSON_CreateObject();
                       cJSON_AddNumberToObject(root, "temperature", OneDecimal(climate->celsius));
                       cJSON_AddNumberToObject(root, "humidity", std::round(climate->humidity));
                       return root;
                   });

    server.AddTool("self.weather.get_today",
                   "Returns today's weather forecast for the owner's area. It knows no other place "
                   "and no other day.",
                   PropertyList(), [&display](const PropertyList&) -> ToolResult {
                       static WeatherClient weather;
                       const auto forecast = weather.GetToday();
                       if (!forecast) {
                           return std::unexpected(forecast.error());
                       }
                       display.SetMood(WeatherMood(forecast->code));
                       cJSON* root = cJSON_CreateObject();
                       cJSON_AddStringToObject(root, "place", forecast->place.c_str());
                       cJSON_AddStringToObject(root, "weather", WeatherText(forecast->code));
                       cJSON_AddNumberToObject(root, "minCelsius", OneDecimal(forecast->min_celsius));
                       cJSON_AddNumberToObject(root, "maxCelsius", OneDecimal(forecast->max_celsius));
                       cJSON_AddNumberToObject(root, "rainPercent", forecast->rain_percent);
                       return root;
                   });

    server.AddTool(
        "self.reminder.add",
        "Stores a reminder. `text`: what to remind about, 1-100 characters, in Vietnamese. "
        "`repeat`: \"once\" or \"daily\". `time`: the owner's local time, \"YYYY-MM-DDTHH:MM\" for "
        "once and in the future, \"HH:MM\" for daily. Returns the stored reminder and the current "
        "time: read its text and time back to the owner.",
        PropertyList({Property("text", kPropertyTypeString), Property("time", kPropertyTypeString),
                      Property("repeat", kPropertyTypeString, std::string("once"))}),
        [&reminders](const PropertyList& arguments) -> ToolResult {
            const auto repeat = arguments["repeat"].value<std::string>();
            if (repeat != "once" && repeat != "daily") {
                return std::unexpected("repeat phải là once hoặc daily");
            }
            auto added = reminders.Add(arguments["text"].value<std::string>(),
                                       arguments["time"].value<std::string>(), repeat == "daily",
                                       /*confirm=*/false);
            if (!added) {
                // The assistant can correct a wrong date only when it knows the right one.
                return std::unexpected(std::string(ReminderErrorText(added.error())) +
                                       ". Bây giờ là " + cat_clock::NowText());
            }
            cJSON_AddStringToObject(*added, "now", cat_clock::NowText().c_str());
            return *added;
        });

    server.AddTool("self.reminder.list", "Returns all reminders with their ids and times.",
                   PropertyList(),
                   [&reminders](const PropertyList&) -> ToolResult { return reminders.ToJson(); });

    server.AddTool("self.reminder.remove",
                   "Deletes one reminder. Get its id from self.reminder.list first.",
                   PropertyList({Property("id", kPropertyTypeInteger)}),
                   [&reminders](const PropertyList& arguments) -> ToolResult {
                       if (!reminders.Remove(arguments["id"].value<int>())) {
                           return std::unexpected("Không có lời nhắc này");
                       }
                       return true;
                   });

    server.AddTool(
        "self.night_light.set",
        "Turns the warm night light on or off. `brightness`: 1-100 percent. `offAfterMinutes`: it "
        "turns off by itself after 5-480 minutes. Use 0 for either to keep the last value when the "
        "owner did not say. Returns the new state.",
        PropertyList({Property("enabled", kPropertyTypeBoolean),
                      Property("brightness", kPropertyTypeInteger, 0, 0, 100),
                      Property("offAfterMinutes", kPropertyTypeInteger, 0, 0, 480)}),
        [&cat](const PropertyList& arguments) -> ToolResult {
            NightLight light = cat.night_light();
            light.enabled = arguments["enabled"].value<bool>();
            if (const int brightness = arguments["brightness"].value<int>(); brightness != 0) {
                light.brightness = brightness;
            }
            if (const int minutes = arguments["offAfterMinutes"].value<int>(); minutes != 0) {
                light.off_after_minutes = minutes;
            }
            if (!light.IsValid()) {
                return std::unexpected("Đèn ngủ chỉ hẹn tắt được sau 5 đến 480 phút");
            }
            if (!cat.SetNightLight(light)) {
                return std::unexpected("Mèo không lưu được");
            }
            return NightLightToJson(cat.night_light());
        });
}
