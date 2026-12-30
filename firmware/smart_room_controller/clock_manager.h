#ifndef CLOCK_MANAGER_H
#define CLOCK_MANAGER_H

#include <stdint.h>

class ClockManager {
public:
    void begin();
    void update();

private:
    uint16_t lastDisplayedHhmm_ = 0xFFFF;
    uint8_t  lastBrightness_    = 0xFF;
    bool     lastColonOn_       = false;
    bool     lastSynced_        = false;
};

#endif // CLOCK_MANAGER_H
