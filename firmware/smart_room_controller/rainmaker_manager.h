#ifndef RAINMAKER_MANAGER_H
#define RAINMAKER_MANAGER_H

#include "app_state.h"

struct RainMakerCallbacks {
    void (*onLightSet)(bool on)       = nullptr;
    void (*onBulbSet)(bool on)        = nullptr;
    void (*onFanPowerSet)(bool on)    = nullptr;
    void (*onFanSpeedSet)(uint8_t spd) = nullptr; // 0..5
};

class RainMakerManager {
public:
    void begin(const AppState& initialState, const RainMakerCallbacks& cb);
    void syncState(const AppState& state);
    void syncClimate(float tempC, float humidityPct);

private:
    static bool initialized_;
};

#endif // RAINMAKER_MANAGER_H
