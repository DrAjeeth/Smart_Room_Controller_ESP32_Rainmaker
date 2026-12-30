#ifndef TOUCH_MANAGER_H
#define TOUCH_MANAGER_H

#include <stdint.h>

class TouchManager {
public:
    void begin();
    void update(void (*onDoubleTap)());

private:
    static bool readTouchActive();

    bool     lastRawActive_   = false;
    bool     committedActive_ = false;
    uint32_t lastDebounceMs_  = 0;

    uint8_t  tapCount_        = 0;
    uint32_t firstTapMs_      = 0;
};

#endif // TOUCH_MANAGER_H
