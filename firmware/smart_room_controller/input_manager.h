#ifndef INPUT_MANAGER_H
#define INPUT_MANAGER_H

#include <stdint.h>

struct InputCallbacks {
    void (*onLightSwitchToggle)() = nullptr;
    void (*onBulbSwitchToggle)()  = nullptr;
    void (*onFanSwitchToggle)()   = nullptr;
    void (*onFanRegulatorSpeed)(uint8_t speed) = nullptr; // 0..5
};

class InputManager {
public:
    void begin();
    void update(const InputCallbacks& cb);

    // Raw/debug accessors
    uint8_t getCommittedRegulatorPattern() const { return regCommittedPattern_; }

private:
    struct SwitchState {
        uint8_t  pin;
        bool     lastRawActive;
        bool     committedActive;
        uint32_t lastChangeMs;
    };

    static bool    readActiveLow(uint8_t pin);
    static uint8_t readNormalizedRegulatorPattern();
    static int8_t  decodeOneHotOrZero(uint8_t pattern); // Returns 0..5 or -1 if invalid

    SwitchState swLight_{};
    SwitchState swBulb_{};
    SwitchState swFan_{};

    uint8_t  regLastRawPattern_   = 0;
    uint8_t  regCommittedPattern_ = 0;
    bool     regHasBaseline_      = false;
    uint32_t regLastChangeMs_     = 0;
};

#endif // INPUT_MANAGER_H
