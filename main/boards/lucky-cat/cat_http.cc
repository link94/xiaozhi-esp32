#include "cat_http.h"

#include <cJSON.h>
#include <esp_log.h>
#include <mdns.h>

#include <cmath>
#include <cstdlib>
#include <memory>

#include "cat_clock.h"
#include "cat_logic/money.h"
#include "cat_profile_json.h"
#include "cat_storage.h"

#define TAG "CatHttp"

namespace {

constexpr size_t kMaxBody = 4096;
constexpr int kMaxPhoneName = 60;

using JsonPtr = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

esp_err_t SendJson(httpd_req_t* req, const std::string& json, const char* status = "200 OK") {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, json.data(), json.size());
}

esp_err_t SendJson(httpd_req_t* req, const JsonPtr& root, const char* status = "200 OK") {
    std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_PrintUnformatted(root.get()),
                                                      cJSON_free);
    return text != nullptr ? SendJson(req, std::string(text.get()), status) : ESP_ERR_NO_MEM;
}

// `error` and `message` are fixed texts that need no escaping.
esp_err_t SendError(httpd_req_t* req, const char* status, const char* error, const char* message) {
    return SendJson(req, std::string(R"({"error":")") + error + R"(","message":")" + message + "\"}",
                    status);
}

esp_err_t SendBadRequest(httpd_req_t* req) {
    return SendError(req, "400 Bad Request", "invalid", "Dữ liệu không hợp lệ");
}

// On failure the reply has been sent, and the handler must return ESP_FAIL to close the
// connection, because part of the body may still be waiting on it.
bool ReadBody(httpd_req_t* req, std::string& body) {
    if (req->content_len > kMaxBody) {
        SendError(req, "413 Payload Too Large", "too_large", "Dữ liệu quá lớn");
        return false;
    }
    body.resize(req->content_len);
    size_t received = 0;
    while (received < body.size()) {
        const int count = httpd_req_recv(req, body.data() + received, body.size() - received);
        if (count <= 0) {
            httpd_resp_send_408(req);
            return false;
        }
        received += count;
    }
    return true;
}

}  // namespace

template <CatHttp::Handler handler, bool needs_token>
void CatHttp::Register(const char* path, httpd_method_t method) {
    httpd_uri_t uri = {};
    uri.uri = path;
    uri.method = method;
    uri.user_ctx = this;
    uri.handler = [](httpd_req_t* req) {
        auto* self = static_cast<CatHttp*>(req->user_ctx);
        if (needs_token && !self->HasValidToken(req)) {
            SendError(req, "401 Unauthorized", "unauthorized", "Cần ghép đôi lại");
            // Closing at once can lose the reply, and the app would not know that it must pair again.
            return req->content_len <= kMaxBody ? ESP_OK : ESP_FAIL;
        }
        return (self->*handler)(req);
    };
    ESP_ERROR_CHECK_WITHOUT_ABORT(httpd_register_uri_handler(server_, &uri));
}

void CatHttp::Start() {
    if (server_ != nullptr) {
        return;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = kPort;
    config.ctrl_port = ESP_HTTPD_DEF_CTRL_PORT + 1;
    config.stack_size = 6144;
    // The assistant needs the rest of the 10 sockets.
    config.max_open_sockets = 3;
    config.lru_purge_enable = true;
    config.max_uri_handlers = 12;
    config.uri_match_fn = httpd_uri_match_wildcard;
    esp_err_t err = httpd_start(&server_, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Server failed to start: %s", esp_err_to_name(err));
        server_ = nullptr;
        return;
    }
    Register<&CatHttp::PostPair, false>("/pair", HTTP_POST);
    Register<&CatHttp::GetStatus>("/status", HTTP_GET);
    Register<&CatHttp::GetProfile>("/profile", HTTP_GET);
    Register<&CatHttp::PatchProfile>("/profile", HTTP_PATCH);
    Register<&CatHttp::GetReminders>("/reminders", HTTP_GET);
    Register<&CatHttp::PostReminder>("/reminders", HTTP_POST);
    Register<&CatHttp::DeleteReminder>("/reminders/*", HTTP_DELETE);
    Register<&CatHttp::PostMoneyEvent>("/money-event", HTTP_POST);
    Register<&CatHttp::PutNightLight>("/night-light", HTTP_PUT);
    Register<&CatHttp::PostFactoryReset>("/factory-reset", HTTP_POST);

    // Without mDNS the app still works with the address shown next to the pairing code.
    err = mdns_init();
    if (err == ESP_OK) {
        err = mdns_hostname_set("lucky-cat");
    }
    if (err == ESP_OK) {
        err = mdns_service_add(cat_storage::LoadProfile().cat_name.c_str(), "_luckycat", "_tcp",
                               kPort, nullptr, 0);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mDNS failed to start: %s", esp_err_to_name(err));
    }
}

void CatHttp::Stop() {
    if (server_ != nullptr) {
        mdns_free();
        httpd_stop(server_);
        server_ = nullptr;
    }
}

bool CatHttp::HasValidToken(httpd_req_t* req) {
    static constexpr char kPrefix[] = "Bearer ";
    char header[128];
    if (httpd_req_get_hdr_value_str(req, "Authorization", header, sizeof(header)) != ESP_OK) {
        return false;
    }
    const std::string value = header;
    return value.starts_with(kPrefix) && pairing_.IsTokenValid(value.substr(sizeof(kPrefix) - 1));
}

esp_err_t CatHttp::PostPair(httpd_req_t* req) {
    std::string body;
    if (!ReadBody(req, body)) {
        return ESP_FAIL;
    }
    JsonPtr root(cJSON_Parse(body.c_str()), cJSON_Delete);
    const cJSON* code = cJSON_GetObjectItemCaseSensitive(root.get(), "code");
    const cJSON* name = cJSON_GetObjectItemCaseSensitive(root.get(), "phoneName");
    if (!cJSON_IsString(code) || !cJSON_IsString(name)) {
        return SendBadRequest(req);
    }
    const int name_length = CountCharacters(name->valuestring);
    if (name_length < 0 || name_length > kMaxPhoneName) {
        return SendBadRequest(req);
    }
    const std::string token = pairing_.Pair(code->valuestring, name->valuestring);
    if (token.empty()) {
        return SendError(req, "403 Forbidden", "wrong_code", "Mã sai hoặc đã hết hạn");
    }
    cat_.Send(CatEvent::kGoodNews);
    return SendJson(req, "{\"token\":\"" + token + "\"}");
}

esp_err_t CatHttp::GetStatus(httpd_req_t* req) {
    JsonPtr root(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddStringToObject(root.get(), "state", CatStateName(cat_.state()));
    cJSON_AddStringToObject(root.get(), "caption", display_.PublicCaption().c_str());
    if (const auto climate = cat_.climate()) {
        cJSON_AddNumberToObject(root.get(), "temperature", std::round(climate->celsius * 10) / 10);
        cJSON_AddNumberToObject(root.get(), "humidity", std::round(climate->humidity));
    } else {
        cJSON_AddNullToObject(root.get(), "temperature");
        cJSON_AddNullToObject(root.get(), "humidity");
    }
    cJSON_AddBoolToObject(root.get(), "timeSynced", !cat_clock::Today().empty());
    cJSON_AddItemToObject(root.get(), "nightLight", NightLightToJson(cat_.night_light()));
    return SendJson(req, root);
}

esp_err_t CatHttp::GetProfile(httpd_req_t* req) {
    return SendJson(req, ProfileToJson(cat_storage::LoadProfile()));
}

esp_err_t CatHttp::PatchProfile(httpd_req_t* req) {
    std::string body;
    if (!ReadBody(req, body)) {
        return ESP_FAIL;
    }
    CatProfile profile = cat_storage::LoadProfile();
    if (!ApplyProfileJson(body, profile)) {
        return SendBadRequest(req);
    }
    if (!cat_storage::SaveProfile(profile)) {
        return SendError(req, "500 Internal Server Error", "storage", "Mèo không lưu được");
    }
    cat_.ApplyProfile(profile);
    mdns_service_instance_name_set("_luckycat", "_tcp", profile.cat_name.c_str());
    return SendJson(req, ProfileToJson(profile));
}

esp_err_t CatHttp::GetReminders(httpd_req_t* req) {
    return SendJson(req, JsonPtr(reminders_.ToJson(), cJSON_Delete));
}

esp_err_t CatHttp::PostReminder(httpd_req_t* req) {
    std::string body;
    if (!ReadBody(req, body)) {
        return ESP_FAIL;
    }
    JsonPtr root(cJSON_Parse(body.c_str()), cJSON_Delete);
    const cJSON* text = cJSON_GetObjectItemCaseSensitive(root.get(), "text");
    const cJSON* time = cJSON_GetObjectItemCaseSensitive(root.get(), "time");
    const cJSON* repeat = cJSON_GetObjectItemCaseSensitive(root.get(), "repeat");
    if (!cJSON_IsString(text) || !cJSON_IsString(time) || !cJSON_IsString(repeat)) {
        return SendBadRequest(req);
    }
    const std::string kind = repeat->valuestring;
    if (kind != "once" && kind != "daily") {
        return SendBadRequest(req);
    }
    const auto added = reminders_.Add(text->valuestring, time->valuestring, kind == "daily",
                                      /*confirm=*/true);
    if (added) {
        return SendJson(req, JsonPtr(*added, cJSON_Delete), "201 Created");
    }
    const char* message = ReminderErrorText(added.error());
    switch (added.error()) {
        case ReminderError::kFull:
            return SendError(req, "409 Conflict", "full", message);
        case ReminderError::kNoClock:
            return SendError(req, "503 Service Unavailable", "no_clock", message);
        case ReminderError::kStorage:
            return SendError(req, "500 Internal Server Error", "storage", message);
        default:
            return SendError(req, "400 Bad Request", "invalid", message);
    }
}

esp_err_t CatHttp::DeleteReminder(httpd_req_t* req) {
    const char* id = req->uri + sizeof("/reminders/") - 1;
    char* end = nullptr;
    const long number = std::strtol(id, &end, 10);
    if (end == id || *end != '\0' || !reminders_.Remove(number)) {
        return SendError(req, "404 Not Found", "not_found", "Không có lời nhắc này");
    }
    httpd_resp_set_status(req, "204 No Content");
    return httpd_resp_send(req, nullptr, 0);
}

// The amount must never reach the log.
esp_err_t CatHttp::PostMoneyEvent(httpd_req_t* req) {
    std::string body;
    if (!ReadBody(req, body)) {
        return ESP_FAIL;
    }
    JsonPtr root(cJSON_Parse(body.c_str()), cJSON_Delete);
    if (!cJSON_IsObject(root.get())) {
        return SendBadRequest(req);
    }
    int64_t amount = 0;
    if (const cJSON* item = cJSON_GetObjectItemCaseSensitive(root.get(), "amount")) {
        if (!cJSON_IsNumber(item) || !(item->valuedouble >= 1 && item->valuedouble <= kMaxMoney)) {
            return SendBadRequest(req);
        }
        amount = static_cast<int64_t>(item->valuedouble);
    }
    cat_.Celebrate(amount);
    return SendJson(req, "{}", "202 Accepted");
}

esp_err_t CatHttp::PutNightLight(httpd_req_t* req) {
    std::string body;
    if (!ReadBody(req, body)) {
        return ESP_FAIL;
    }
    const auto light = ParseNightLight(body);
    if (!light) {
        return SendBadRequest(req);
    }
    if (!cat_.SetNightLight(*light)) {
        return SendError(req, "500 Internal Server Error", "storage", "Mèo không lưu được");
    }
    return SendJson(req, JsonPtr(NightLightToJson(cat_.night_light()), cJSON_Delete));
}

esp_err_t CatHttp::PostFactoryReset(httpd_req_t* req) {
    std::string body;
    if (!ReadBody(req, body)) {
        return ESP_FAIL;
    }
    JsonPtr root(cJSON_Parse(body.c_str()), cJSON_Delete);
    if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root.get(), "confirm"))) {
        return SendBadRequest(req);
    }
    cat_storage::FactoryReset();
    return SendJson(req, "{}", "202 Accepted");
}
