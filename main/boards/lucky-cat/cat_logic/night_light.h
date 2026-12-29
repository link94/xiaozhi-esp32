#ifndef NIGHT_LIGHT_H
#define NIGHT_LIGHT_H

// Limits are in data-model.md.
struct NightLight {
    bool enabled = false;
    int brightness = 30;
    int off_after_minutes = 60;

    bool IsValid() const {
        return brightness >= 1 && brightness <= 100 && off_after_minutes >= 5 &&
               off_after_minutes <= 480;
    }
};

#endif  // NIGHT_LIGHT_H
