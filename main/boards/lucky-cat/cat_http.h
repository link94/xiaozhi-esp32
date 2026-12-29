#ifndef CAT_HTTP_H
#define CAT_HTTP_H

#include <esp_http_server.h>

#include <string>

#include "cat_controller.h"
#include "cat_display.h"
#include "cat_logic/cat_profile.h"
#include "cat_pairing.h"
#include "cat_reminders.h"

// Part A of contracts/cat-interfaces.md: the API for the phone app, on the home Wi-Fi only.
class CatHttp {
public:
    // Not 80, which the Wi-Fi setup page uses.
    static constexpr int kPort = 8080;

    CatHttp(CatController& cat, CatDisplay& display, CatPairing& pairing,
            CatReminders& reminders)
        : cat_(cat), display_(display), pairing_(pairing), reminders_(reminders) {}

    // Start and Stop must be called from the same task.
    void Start();
    void Stop();

private:
    CatController& cat_;
    CatDisplay& display_;
    CatPairing& pairing_;
    CatReminders& reminders_;
    httpd_handle_t server_ = nullptr;

    using Handler = esp_err_t (CatHttp::*)(httpd_req_t*);
    template <Handler handler, bool needs_token = true>
    void Register(const char* path, httpd_method_t method);

    bool HasValidToken(httpd_req_t* req);
    esp_err_t PostPair(httpd_req_t* req);
    esp_err_t GetStatus(httpd_req_t* req);
    esp_err_t GetProfile(httpd_req_t* req);
    esp_err_t PatchProfile(httpd_req_t* req);
    esp_err_t GetReminders(httpd_req_t* req);
    esp_err_t PostReminder(httpd_req_t* req);
    esp_err_t DeleteReminder(httpd_req_t* req);
    esp_err_t PostMoneyEvent(httpd_req_t* req);
    esp_err_t PutNightLight(httpd_req_t* req);
    esp_err_t PostFactoryReset(httpd_req_t* req);
};

#endif  // CAT_HTTP_H
