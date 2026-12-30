#ifndef RELAY_MANAGER_H
#define RELAY_MANAGER_H

#include <stdint.h>

// Sole owner of the 74HC595 shift register (active-low: 0 = ON, 1 = OFF).
class RelayManager {
public:
    void begin();
    void update(); // Drives non-blocking break-before-make fan speed dead-time

    void setLight(bool on);        // Controls Q0 only (preserves Q1–Q7)
    void setBulb(bool on);         // Controls Q1 only (preserves Q0, Q2–Q7)
    void setFanSpeed(uint8_t spd); // Controls Q4–Q7 only (0..5), preserves Q0–Q3

    uint8_t getShiftByte() const { return shiftByte_; }
    uint8_t getCurrentFanSpeed() const { return currentFanSpeed_; }

private:
    void writeShiftRegister(uint8_t value);

    uint8_t  shiftByte_          = 0xFF; // Active-low: 0xFF = all relays OFF
    uint8_t  currentFanSpeed_    = 0;
    uint8_t  pendingFanSpeed_    = 0;
    bool     inDeadTime_         = false;
    uint32_t deadTimeStartMs_    = 0;
};

#endif // RELAY_MANAGER_H
