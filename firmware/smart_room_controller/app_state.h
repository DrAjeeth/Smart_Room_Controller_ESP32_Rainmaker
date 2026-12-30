#ifndef APP_STATE_H
#define APP_STATE_H

#include <stdint.h>

struct AppState {
    bool    lightPower;       // AC Tubelight (Q0)
    bool    bulbPower;        // Smart Lamp   (Q1)
    bool    fanPower;         // Ceiling Fan power
    uint8_t fanSpeed;         // Active fan speed (0 when OFF, 1..5 when ON)
    uint8_t lastNonZeroSpeed; // Last nonzero fan speed (1..5), preserved across OFF
};

#endif // APP_STATE_H
