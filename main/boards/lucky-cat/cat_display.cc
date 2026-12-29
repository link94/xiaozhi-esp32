#include "cat_display.h"

#include <cstring>

#include "assets/lang_config.h"

LV_FONT_DECLARE(font_cat_20);

namespace {

constexpr int kEyeX = 70;
constexpr int kEyeY = -47;
constexpr int kMouthY = 10;
// The Wi-Fi setup hint needs three lines; cutting it would hide the address to open.
constexpr int kCaptionLines = 3;
constexpr int kCaptionLineSpace = -6;
constexpr int kAnimationMs = 100;
constexpr int kBlinkEveryTicks = 40;

enum class Eyes { kOpen, kSmiling, kClosed };
enum class Mouth { kSmile, kFrown, kOpen, kNone };

struct Face {
    Eyes eyes;
    int eye_width, eye_height, look_x, look_y;
    Mouth mouth;
    uint32_t color;
    bool cheeks;
};

Face FaceFor(CatState state, Mood mood) {
    switch (state) {
        case CatState::kSleeping:
            return {Eyes::kClosed, 0, 0, 0, 0, Mouth::kNone, 0x4A6A80, false};
        case CatState::kGreeting:
        case CatState::kHappy:
            return {Eyes::kSmiling, 0, 0, 0, 0, Mouth::kSmile, 0xBFEFFF, true};
        case CatState::kFortune:
            return {Eyes::kSmiling, 0, 0, 0, 0, Mouth::kOpen, 0xFF9AC8, true};
        case CatState::kListening:
            return {Eyes::kOpen, 58, 78, 0, 0, Mouth::kNone, 0x40E0FF, false};
        case CatState::kThinking:
            return {Eyes::kOpen, 46, 34, 16, -14, Mouth::kNone, 0xB9A5FF, false};
        case CatState::kSpeaking:
            if (mood == Mood::kSunny) {
                return {Eyes::kSmiling, 0, 0, 0, 0, Mouth::kOpen, 0xFFD54A, true};
            }
            if (mood == Mood::kRainy) {
                return {Eyes::kOpen, 46, 34, 0, 8, Mouth::kOpen, 0x6FA8FF, false};
            }
            return {Eyes::kOpen, 46, 62, 0, 0, Mouth::kOpen, 0xBFEFFF, true};
        case CatState::kRinging:
            return {Eyes::kOpen, 58, 78, 0, 0, Mouth::kOpen, 0xFFA040, false};
        case CatState::kCelebrating:
            return {Eyes::kSmiling, 0, 0, 0, 0, Mouth::kOpen, 0xFFD54A, true};
        case CatState::kError:
            return {Eyes::kOpen, 52, 10, 0, 0, Mouth::kFrown, 0xFF6060, false};
        case CatState::kIdle:
            break;
    }
    return {Eyes::kOpen, 46, 62, 0, 0, Mouth::kSmile, 0xBFEFFF, false};
}

lv_obj_t* CreateBlob(lv_obj_t* parent) {
    auto* blob = lv_obj_create(parent);
    lv_obj_remove_style_all(blob);
    lv_obj_set_style_bg_opa(blob, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(blob, LV_RADIUS_CIRCLE, 0);
    return blob;
}

lv_obj_t* CreateArc(lv_obj_t* parent, int size) {
    auto* arc = lv_arc_create(parent);
    lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
    lv_obj_remove_style(arc, nullptr, LV_PART_INDICATOR);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(arc, size, size);
    lv_obj_set_style_arc_width(arc, 10, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    return arc;
}

void SetVisible(lv_obj_t* obj, bool visible) {
    if (visible) {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

lv_obj_t* CreateCaption(lv_obj_t* parent, int width) {
    auto* caption = lv_label_create(parent);
    lv_obj_set_width(caption, width);
    lv_obj_set_style_text_line_space(caption, kCaptionLineSpace, 0);
    lv_obj_set_style_max_height(
        caption,
        kCaptionLines * (lv_font_get_line_height(&font_cat_20) + kCaptionLineSpace) -
            kCaptionLineSpace,
        0);
    lv_obj_set_style_text_font(caption, &font_cat_20, 0);
    lv_obj_set_style_text_color(caption, lv_color_white(), 0);
    lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(caption, LV_LABEL_LONG_DOT);
    lv_obj_align(caption, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_label_set_text(caption, "");
    return caption;
}

}  // namespace

void CatDisplay::SetupUI() {
    if (setup_ui_called_) {
        return;
    }
    SpiLcdDisplay::SetupUI();

    {
        DisplayLockGuard lock(this);
        face_ = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(face_);
        lv_obj_set_size(face_, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_color(face_, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(face_, LV_OPA_COVER, 0);
        lv_obj_remove_flag(face_, LV_OBJ_FLAG_SCROLLABLE);

        for (int i = 0; i < 2; i++) {
            const int side = i == 0 ? -1 : 1;
            eyes_[i] = CreateBlob(face_);
            eye_arcs_[i] = CreateArc(face_, 60);
            cheeks_[i] = CreateBlob(face_);
            lv_obj_set_size(cheeks_[i], 30, 16);
            lv_obj_set_style_bg_color(cheeks_[i], lv_color_hex(0xFF5A9E), 0);
            lv_obj_align(cheeks_[i], LV_ALIGN_CENTER, side * 115, 0);
        }
        mouth_arc_ = CreateArc(face_, 40);
        mouth_open_ = CreateBlob(face_);
        lv_obj_align(mouth_open_, LV_ALIGN_CENTER, 0, kMouthY);

        caption_ = CreateCaption(face_, width_ - 16);
        banner_ = CreateCaption(face_, width_ - 16);
        SetVisible(banner_, false);
        climate_ = lv_label_create(face_);
        lv_obj_set_style_text_font(climate_, &font_cat_20, 0);
        lv_obj_set_style_text_color(climate_, lv_color_hex(0x9AA8B0), 0);
        lv_obj_align(climate_, LV_ALIGN_TOP_MID, 0, 4);
        lv_label_set_text(climate_, "");

        lv_timer_create(
            [](lv_timer_t* timer) {
                static_cast<CatDisplay*>(lv_timer_get_user_data(timer))->Animate();
            },
            kAnimationMs, this);
    }
    ShowFace(CatState::kIdle);
}

void CatDisplay::ShowFace(CatState state) {
    DisplayLockGuard lock(this);
    if (face_ == nullptr) {
        return;
    }
    state_ = state;
    tick_ = 0;

    const Face face = FaceFor(state, mood_);
    const auto color = lv_color_hex(face.color);
    for (int i = 0; i < 2; i++) {
        const int x = (i == 0 ? -kEyeX : kEyeX) + face.look_x;
        SetVisible(eyes_[i], face.eyes == Eyes::kOpen);
        SetVisible(eye_arcs_[i], face.eyes != Eyes::kOpen);
        SetVisible(cheeks_[i], face.cheeks);
        lv_obj_set_style_bg_color(eyes_[i], color, 0);
        lv_obj_set_size(eyes_[i], face.eye_width, face.eye_height);
        lv_obj_align(eyes_[i], LV_ALIGN_CENTER, x, kEyeY + face.look_y);
        lv_obj_set_style_arc_color(eye_arcs_[i], color, LV_PART_MAIN);
        // Angles run clockwise from 3 o'clock: 200-340 is an upper arc, 20-160 a lower one.
        if (face.eyes == Eyes::kSmiling) {
            lv_arc_set_bg_angles(eye_arcs_[i], 200, 340);
        } else {
            lv_arc_set_bg_angles(eye_arcs_[i], 20, 160);
        }
        lv_obj_align(eye_arcs_[i], LV_ALIGN_CENTER, x,
                     face.eyes == Eyes::kSmiling ? kEyeY + 12 : kEyeY - 12);
    }

    const bool frown = face.mouth == Mouth::kFrown;
    SetVisible(mouth_arc_, frown || face.mouth == Mouth::kSmile);
    lv_obj_set_style_arc_color(mouth_arc_, color, LV_PART_MAIN);
    if (frown) {
        lv_arc_set_bg_angles(mouth_arc_, 200, 340);
    } else {
        lv_arc_set_bg_angles(mouth_arc_, 20, 160);
    }
    lv_obj_align(mouth_arc_, LV_ALIGN_CENTER, 0, frown ? kMouthY + 12 : kMouthY - 8);
    SetVisible(mouth_open_, face.mouth == Mouth::kOpen);
    lv_obj_set_style_bg_color(mouth_open_, color, 0);
    lv_obj_set_size(mouth_open_, 30, 24);
}

// Runs in the LVGL task, which already holds the display lock.
void CatDisplay::Animate() {
    tick_++;
    const Face face = FaceFor(state_, mood_);
    if (face.eyes == Eyes::kOpen && state_ != CatState::kError) {
        const bool blink = tick_ % kBlinkEveryTicks == 0;
        for (auto* eye : eyes_) {
            lv_obj_set_height(eye, blink ? 6 : face.eye_height);
        }
    }
    if (face.mouth == Mouth::kOpen) {
        lv_obj_set_height(mouth_open_, tick_ % 4 < 2 ? 24 : 10);
    }
}

void CatDisplay::SetMood(Mood mood) {
    DisplayLockGuard lock(this);
    if (mood != mood_) {
        mood_ = mood;
        ShowFace(state_);
    }
}

void CatDisplay::ShowClimate(const std::string& text) {
    DisplayLockGuard lock(this);
    if (climate_ != nullptr) {
        lv_label_set_text(climate_, text.c_str());
    }
}

// The assistant calls this right before it turns the microphone on, so the listening face is
// always there first.
void CatDisplay::SetStatus(const char* status) {
    SpiLcdDisplay::SetStatus(status);
    if (std::strcmp(status, Lang::Strings::LISTENING) == 0) {
        ShowFace(CatState::kListening);
    }
}

void CatDisplay::SetChatMessage(const char* role, const char* content) {
    if (std::strcmp(role, "user") == 0) {
        speaker_ = Speaker::kUser;
    } else if (std::strcmp(role, "assistant") == 0) {
        speaker_ = Speaker::kAssistant;
    }
    DisplayLockGuard lock(this);
    caption_text_ = content != nullptr ? content : "";
    if (caption_ != nullptr) {
        lv_label_set_text(caption_, caption_text_.c_str());
    }
}

void CatDisplay::RemoveChatMessage(const char* role, const char* content) {
    DisplayLockGuard lock(this);
    if (content != nullptr && caption_text_ == content) {
        SetChatMessage(role, "");
    }
}

void CatDisplay::ClearChatMessages() { SetChatMessage("system", ""); }

void CatDisplay::ShowBanner(const std::string& text, bool is_private) {
    DisplayLockGuard lock(this);
    banner_text_ = text;
    banner_visible_ = true;
    banner_private_ = is_private;
    if (banner_ != nullptr) {
        lv_label_set_text(banner_, text.c_str());
        SetVisible(banner_, true);
        SetVisible(caption_, false);
    }
}

void CatDisplay::HideBanner() {
    DisplayLockGuard lock(this);
    banner_visible_ = false;
    if (banner_ != nullptr) {
        SetVisible(banner_, false);
        SetVisible(caption_, true);
    }
}

std::string CatDisplay::PublicCaption() {
    DisplayLockGuard lock(this);
    if (!banner_visible_) {
        return caption_text_;
    }
    return banner_private_ ? "" : banner_text_;
}
