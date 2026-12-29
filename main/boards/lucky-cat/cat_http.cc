#include "cat_http.h"

#include <cJSON.h>
#include <esp_log.h>
#include <mdns.h>

#include <memory>

#include "cat_clock.h"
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

esp_err_t SendJson(httpd_req_t* req, const JsonPtr& root) {
    std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_PrintUnformatted(root.get()),
                                                      cJSON_free);
    return text != nullptr ? SendJson(req, std::string(text.get())) : ESP_ERR_NO_MEM;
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
            return ESP_FAIL;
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
    // The room sensor is added with user story 5.
    cJSON_AddNullToObject(root.get(), "temperature");
    cJSON_AddNullToObject(root.get(), "humidity");
    cJSON_AddBoolToObject(root.get(), "timeSynced", !cat_clock::Today().empty());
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
