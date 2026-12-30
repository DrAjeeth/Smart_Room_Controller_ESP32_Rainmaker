#include "storage_manager.h"
#include "config.h"
#include <Arduino.h>

void StorageManager::begin(AppState& state) {
    prefs_.begin(NVS_NAMESPACE, false);

    state.lightPower       = prefs_.getBool(NVS_KEY_LIGHT, DEFAULT_LIGHT_POWER);
    state.bulbPower        = prefs_.getBool(NVS_KEY_BULB, DEFAULT_BULB_POWER);
    state.fanPower         = prefs_.getBool(NVS_KEY_FAN_PWR, DEFAULT_FAN_POWER);
    state.fanSpeed         = prefs_.getUChar(NVS_KEY_FAN_SPEED, 0);
    state.lastNonZeroSpeed = prefs_.getUChar(NVS_KEY_FAN_LAST, DEFAULT_FAN_LAST_SPEED);

    // Sanitize loaded values
    if (state.lastNonZeroSpeed < 1 || state.lastNonZeroSpeed > 5) {
        state.lastNonZeroSpeed = DEFAULT_FAN_LAST_SPEED;
    }

    if (state.fanPower) {
        if (state.fanSpeed < 1 || state.fanSpeed > 5) {
            state.fanSpeed = state.lastNonZeroSpeed;
        } else {
            state.lastNonZeroSpeed = state.fanSpeed;
        }
    } else {
        state.fanSpeed = 0;
    }

    lastSaved_ = state;
    dirty_     = false;
}

void StorageManager::markDirty() {
    if (!dirty_) {
        dirty_        = true;
        dirtySinceMs_ = millis();
    } else {
        dirtySinceMs_ = millis(); // Coalesce rapid updates
    }
}

void StorageManager::update(const AppState& state) {
    if (!dirty_) {
        return;
    }

    if (static_cast<uint32_t>(millis() - dirtySinceMs_) < NVS_SAVE_DEBOUNCE_MS) {
        return;
    }

    dirty_ = false;

    if (state.lightPower != lastSaved_.lightPower) {
        prefs_.putBool(NVS_KEY_LIGHT, state.lightPower);
        lastSaved_.lightPower = state.lightPower;
    }
    if (state.bulbPower != lastSaved_.bulbPower) {
        prefs_.putBool(NVS_KEY_BULB, state.bulbPower);
        lastSaved_.bulbPower = state.bulbPower;
    }
    if (state.fanPower != lastSaved_.fanPower) {
        prefs_.putBool(NVS_KEY_FAN_PWR, state.fanPower);
        lastSaved_.fanPower = state.fanPower;
    }
    if (state.fanSpeed != lastSaved_.fanSpeed) {
        prefs_.putUChar(NVS_KEY_FAN_SPEED, state.fanSpeed);
        lastSaved_.fanSpeed = state.fanSpeed;
    }
    if (state.lastNonZeroSpeed != lastSaved_.lastNonZeroSpeed) {
        prefs_.putUChar(NVS_KEY_FAN_LAST, state.lastNonZeroSpeed);
        lastSaved_.lastNonZeroSpeed = state.lastNonZeroSpeed;
    }
}
