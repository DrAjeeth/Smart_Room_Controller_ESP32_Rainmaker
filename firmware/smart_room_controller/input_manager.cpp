#include "input_manager.h"
#include "config.h"
#include <Arduino.h>

bool InputManager::readActiveLow(uint8_t pin) {
    // Active-low normalization: raw LOW -> logical 1 (true), raw HIGH -> logical 0 (false)
    return digitalRead(pin) == LOW;
}

uint8_t InputManager::readNormalizedRegulatorPattern() {
    // Bit order: [4]=S1(GPIO39), [3]=S2(GPIO32), [2]=S3(GPIO23), [1]=S4(GPIO13), [0]=S5(GPIO14)
    uint8_t pattern = 0;
    if (readActiveLow(PIN_REG_S1)) pattern |= 0b10000;
    if (readActiveLow(PIN_REG_S2)) pattern |= 0b01000;
    if (readActiveLow(PIN_REG_S3)) pattern |= 0b00100;
    if (readActiveLow(PIN_REG_S4)) pattern |= 0b00010;
    if (readActiveLow(PIN_REG_S5)) pattern |= 0b00001;
    return pattern;
}

int8_t InputManager::decodeOneHotOrZero(uint8_t pattern) {
    switch (pattern) {
        case 0b00000: return 0;
        case 0b10000: return 1;
        case 0b01000: return 2;
        case 0b00100: return 3;
        case 0b00010: return 4;
        case 0b00001: return 5;
        default:      return -1; // Reject multi-bit / transient noise patterns
    }
}

void InputManager::begin() {
    // GPIO35, 36, 39 are input-only with NO internal pull-ups (external pull-ups required)
    pinMode(PIN_SW_FAN, INPUT);
    pinMode(PIN_REG_S2, INPUT);
    pinMode(PIN_REG_S4, INPUT);

    // GPIO13, 14, 16, 17, 23 are bidirectional and support INPUT_PULLUP
    pinMode(PIN_SW_LIGHT, INPUT_PULLUP);
    pinMode(PIN_SW_BULB,  INPUT_PULLUP);
    pinMode(PIN_REG_S1,   INPUT_PULLUP);
    pinMode(PIN_REG_S3,   INPUT_PULLUP);
    pinMode(PIN_REG_S5,   INPUT_PULLUP);

    const uint32_t now = millis();

    // Capture boot-time wall switch baselines without triggering toggles
    swLight_ = { PIN_SW_LIGHT, readActiveLow(PIN_SW_LIGHT), false, now };
    swLight_.committedActive = swLight_.lastRawActive;

    swBulb_ = { PIN_SW_BULB, readActiveLow(PIN_SW_BULB), false, now };
    swBulb_.committedActive = swBulb_.lastRawActive;

    swFan_ = { PIN_SW_FAN, readActiveLow(PIN_SW_FAN), false, now };
    swFan_.committedActive = swFan_.lastRawActive;

    // Capture boot-time regulator baseline so it does NOT override restored NVS state
    regLastRawPattern_ = readNormalizedRegulatorPattern();
    regLastChangeMs_   = now;
    if (decodeOneHotOrZero(regLastRawPattern_) >= 0) {
        regCommittedPattern_ = regLastRawPattern_;
        regHasBaseline_      = true;
    } else {
        regCommittedPattern_ = 0xFF;
        regHasBaseline_      = false;
    }
}

void InputManager::update(const InputCallbacks& cb) {
    const uint32_t now = millis();

    // Helper lambda for both-edge latching wall switches
    auto updateSwitch = [&](SwitchState& sw, void (*onToggle)()) {
        const bool raw = readActiveLow(sw.pin);
        if (raw != sw.lastRawActive) {
            sw.lastRawActive = raw;
            sw.lastChangeMs  = now;
        }
        if ((static_cast<uint32_t>(now - sw.lastChangeMs) >= SWITCH_DEBOUNCE_MS) &&
            (raw != sw.committedActive)) {
            sw.committedActive = raw; // Edge detected (HIGH->LOW or LOW->HIGH)
            if (onToggle != nullptr) {
                onToggle();
            }
        }
    };

    updateSwitch(swLight_, cb.onLightSwitchToggle);
    updateSwitch(swBulb_,  cb.onBulbSwitchToggle);
    updateSwitch(swFan_,   cb.onFanSwitchToggle);

    // Whole 5-bit unit debouncing/settling for break-before-make fan regulator
    const uint8_t pattern = readNormalizedRegulatorPattern();
    if (pattern != regLastRawPattern_) {
        regLastRawPattern_ = pattern;
        regLastChangeMs_   = now;
    }

    if (static_cast<uint32_t>(now - regLastChangeMs_) >= REGULATOR_SETTLE_MS) {
        const int8_t decoded = decodeOneHotOrZero(pattern);
        if (decoded >= 0) {
            if (!regHasBaseline_) {
                // First valid reading after an ambiguous boot sample becomes baseline only
                regCommittedPattern_ = pattern;
                regHasBaseline_      = true;
            } else if (pattern != regCommittedPattern_) {
                regCommittedPattern_ = pattern;
                if (cb.onFanRegulatorSpeed != nullptr) {
                    cb.onFanRegulatorSpeed(static_cast<uint8_t>(decoded));
                }
            }
        }
    }
}
