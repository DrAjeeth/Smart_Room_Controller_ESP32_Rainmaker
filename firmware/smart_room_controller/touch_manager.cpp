#include "touch_manager.h"
#include "config.h"
#include <Arduino.h>

bool TouchManager::readTouchActive() {
    const int level = digitalRead(PIN_TOUCH_TTP);
    return TOUCH_ACTIVE_HIGH ? (level == HIGH) : (level == LOW);
}

void TouchManager::begin() {
    pinMode(PIN_TOUCH_TTP, INPUT);
    const uint32_t now = millis();
    lastRawActive_   = readTouchActive();
    committedActive_ = lastRawActive_;
    lastDebounceMs_  = now;
    tapCount_        = 0;
    firstTapMs_      = 0;
}

void TouchManager::update(void (*onDoubleTap)()) {
    const uint32_t now = millis();

    // Expire pending single tap if double-tap window elapsed
    if (tapCount_ == 1 && static_cast<uint32_t>(now - firstTapMs_) > TOUCH_DOUBLE_TAP_MS) {
        tapCount_ = 0;
    }

    const bool raw = readTouchActive();
    if (raw != lastRawActive_) {
        lastRawActive_  = raw;
        lastDebounceMs_ = now;
    }

    if (static_cast<uint32_t>(now - lastDebounceMs_) >= TOUCH_DEBOUNCE_MS &&
        raw != committedActive_) {
        committedActive_ = raw;

        // Count rising (touch press) edges
        if (committedActive_) {
            if (tapCount_ == 0) {
                tapCount_   = 1;
                firstTapMs_ = now;
            } else {
                tapCount_ = 0;
                if (onDoubleTap != nullptr) {
                    onDoubleTap();
                }
            }
        }
    }
}
