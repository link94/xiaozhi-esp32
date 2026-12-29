#ifndef CAT_DISPLAY_H
#define CAT_DISPLAY_H

#include <atomic>
#include <string>

#include "cat_logic/cat_state.h"
#include "cat_logic/conversation.h"
#include "cat_logic/weather.h"
#include "display/lcd_display.h"

// Draws the cat's face over the standard UI. The assistant calls SetEmotion() on its own; those
// calls are ignored so that the face, arm, lights and sound always show the same state.
class CatDisplay : public SpiLcdDisplay {
public:
    using SpiLcdDisplay::SpiLcdDisplay;

    void SetupUI() override;
    void SetStatus(const char* status) override;
    bool SetEmotion(const char* emotion) override { return true; }
    void SetChatMessage(const char* role, const char* content) override;
    void RemoveChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override;

    void ShowFace(CatState state);
    // Changes the speaking face until it is set back.
    void SetMood(Mood mood);
    // A small line at the top; an empty text hides it.
    void ShowClimate(const std::string& text);
    // Covers the caption without losing it: it may hold the Wi-Fi instructions.
    // `is_private` keeps the text out of PublicCaption().
    void ShowBanner(const std::string& text, bool is_private = false);
    void HideBanner();
    // The text on the display as phones may see it.
    std::string PublicCaption();
    // Who spoke last since the previous call.
    Speaker TakeSpeaker() { return speaker_.exchange(Speaker::kNone); }

private:
    lv_obj_t* face_ = nullptr;
    lv_obj_t* eyes_[2] = {};
    lv_obj_t* eye_arcs_[2] = {};
    lv_obj_t* cheeks_[2] = {};
    lv_obj_t* mouth_arc_ = nullptr;
    lv_obj_t* mouth_open_ = nullptr;
    lv_obj_t* caption_ = nullptr;
    lv_obj_t* banner_ = nullptr;
    lv_obj_t* climate_ = nullptr;
    // Copies, because a label replaces the end of a text that is too long with dots.
    std::string caption_text_;
    std::atomic<Speaker> speaker_ = Speaker::kNone;
    std::string banner_text_;
    bool banner_visible_ = false;
    bool banner_private_ = false;
    CatState state_ = CatState::kIdle;
    Mood mood_ = Mood::kNone;
    int tick_ = 0;

    void Animate();
};

#endif  // CAT_DISPLAY_H
