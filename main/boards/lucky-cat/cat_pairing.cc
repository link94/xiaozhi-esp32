#include "cat_pairing.h"

#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <psa/crypto.h>

#include <cstdio>
#include <ctime>
#include <vector>

#include "settings.h"

#define TAG "CatPairing"

static constexpr int kMaxPhones = 5;
static constexpr size_t kHashLength = 64;

static int64_t NowMs() { return esp_timer_get_time() / 1000; }

static std::string PhoneKey(int index) { return "phone" + std::to_string(index); }

static std::string ToHex(const uint8_t* data, size_t size) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string hex;
    for (size_t i = 0; i < size; i++) {
        hex += kDigits[data[i] >> 4];
        hex += kDigits[data[i] & 0xF];
    }
    return hex;
}

// Returns an empty string on failure.
static std::string Hash(const std::string& token) {
    uint8_t digest[32];
    size_t length = 0;
    if (psa_crypto_init() != PSA_SUCCESS ||
        psa_hash_compute(PSA_ALG_SHA_256, reinterpret_cast<const uint8_t*>(token.data()),
                         token.size(), digest, sizeof(digest), &length) != PSA_SUCCESS) {
        ESP_LOGE(TAG, "SHA-256 failed");
        return "";
    }
    return ToHex(digest, length);
}

void CatPairing::ShowNewCode() {
    char code[7];
    snprintf(code, sizeof(code), "%06u", static_cast<unsigned>(esp_random() % 1000000));
    std::lock_guard<std::mutex> lock(mutex_);
    code_.Start(code, NowMs());
}

std::string CatPairing::CurrentCode() {
    std::lock_guard<std::mutex> lock(mutex_);
    return code_.Current(NowMs());
}

std::string CatPairing::Pair(const std::string& code, const std::string& phone_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!code_.Use(code, NowMs())) {
        return "";
    }

    uint8_t random[32];
    esp_fill_random(random, sizeof(random));
    const std::string token = ToHex(random, sizeof(random));
    const std::string hash = Hash(token);
    if (hash.empty()) {
        return "";
    }

    // Oldest first, so a sixth phone replaces the one paired longest ago.
    Settings settings("cat", true);
    std::vector<std::string> phones;
    for (int i = 0; i < kMaxPhones; i++) {
        std::string phone = settings.GetString(PhoneKey(i));
        if (!phone.empty()) {
            phones.push_back(std::move(phone));
        }
    }
    if (phones.size() == kMaxPhones) {
        phones.erase(phones.begin());
    }
    phones.push_back(hash + " " + std::to_string(time(nullptr)) + " " + phone_name);
    for (size_t i = 0; i < phones.size(); i++) {
        settings.SetString(PhoneKey(i), phones[i]);
    }
    ESP_LOGI(TAG, "Phone paired, %u in total", static_cast<unsigned>(phones.size()));
    return token;
}

bool CatPairing::IsTokenValid(const std::string& token) {
    const std::string hash = Hash(token);
    if (hash.empty()) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    Settings settings("cat");
    for (int i = 0; i < kMaxPhones; i++) {
        if (settings.GetString(PhoneKey(i)).substr(0, kHashLength) == hash) {
            return true;
        }
    }
    return false;
}
