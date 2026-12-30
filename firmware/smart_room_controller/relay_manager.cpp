#include "relay_manager.h"
#include "config.h"
#include <Arduino.h>

void RelayManager::begin() {
    // External 10k pull-up keeps OE HIGH (Hi-Z) until pinMode drives it
    pinMode(PIN_SR_OE, OUTPUT);
    digitalWrite(PIN_SR_OE, HIGH);

    pinMode(PIN_SR_RCLK, OUTPUT);
    pinMode(PIN_SR_SRCLK, OUTPUT);
    pinMode(PIN_SR_SER, OUTPUT);

    digitalWrite(PIN_SR_RCLK, LOW);
    digitalWrite(PIN_SR_SRCLK, LOW);
    digitalWrite(PIN_SR_SER, LOW);

    // Ensure all relays start OFF (active-low: 0xFF) before enabling OE
    shiftByte_       = RELAY_ALL_OFF;
    currentFanSpeed_ = 0;
    pendingFanSpeed_ = 0;
    inDeadTime_      = false;
    writeShiftRegister(shiftByte_);

    digitalWrite(PIN_SR_OE, LOW);
}

void RelayManager::update() {
    if (!inDeadTime_) {
        return;
    }

    if (static_cast<uint32_t>(millis() - deadTimeStartMs_) >= RELAY_DEADTIME_MS) {
        inDeadTime_ = false;
        const uint8_t preserved = (shiftByte_ & RELAY_LIGHT_MASK) | RELAY_EMPTY_MASK;
        shiftByte_ = preserved | (FAN_SPEED_MASKS[pendingFanSpeed_] & RELAY_FAN_MASK);
        currentFanSpeed_ = pendingFanSpeed_;
        writeShiftRegister(shiftByte_);
    }
}

void RelayManager::setLight(bool on) {
    uint8_t next = shiftByte_;
    if (on) {
        next &= static_cast<uint8_t>(~(1U << RELAY_LIGHT_BIT));
    } else {
        next |= static_cast<uint8_t>(1U << RELAY_LIGHT_BIT);
    }
    next |= RELAY_EMPTY_MASK; // Keep Q0, Q5 forced HIGH (OFF)

    if (next != shiftByte_) {
        shiftByte_ = next;
        writeShiftRegister(shiftByte_);
    }
}

void RelayManager::setBulb(bool on) {
    uint8_t next = shiftByte_;
    if (on) {
        next &= static_cast<uint8_t>(~(1U << RELAY_BULB_BIT));
    } else {
        next |= static_cast<uint8_t>(1U << RELAY_BULB_BIT);
    }
    next |= RELAY_EMPTY_MASK; // Keep Q0, Q5 forced HIGH (OFF)

    if (next != shiftByte_) {
        shiftByte_ = next;
        writeShiftRegister(shiftByte_);
    }
}

void RelayManager::setFanSpeed(uint8_t spd) {
    if (spd > 5) {
        spd = 5;
    }

    // Immediate OFF (also cancels any pending dead-time transition)
    if (spd == 0) {
        inDeadTime_      = false;
        pendingFanSpeed_ = 0;
        if (currentFanSpeed_ != 0 || ((shiftByte_ & RELAY_FAN_MASK) != RELAY_FAN_MASK)) {
            const uint8_t preserved = (shiftByte_ & RELAY_LIGHT_MASK) | RELAY_EMPTY_MASK;
            shiftByte_ = preserved | (FAN_SPEED_MASKS[0] & RELAY_FAN_MASK);
            currentFanSpeed_ = 0;
            writeShiftRegister(shiftByte_);
        }
        return;
    }

    // Already at target speed and not waiting on a transition
    if (!inDeadTime_ && currentFanSpeed_ == spd) {
        return;
    }

    // If waiting in dead-time for a different speed, update target cleanly
    if (inDeadTime_) {
        pendingFanSpeed_ = spd;
        return;
    }

    // Switching from OFF (0) -> nonzero speed: no break-before-make dead-time needed
    if (currentFanSpeed_ == 0) {
        const uint8_t preserved = (shiftByte_ & RELAY_LIGHT_MASK) | RELAY_EMPTY_MASK;
        shiftByte_ = preserved | (FAN_SPEED_MASKS[spd] & RELAY_FAN_MASK);
        currentFanSpeed_ = spd;
        pendingFanSpeed_ = spd;
        writeShiftRegister(shiftByte_);
        return;
    }

    // Switching between two nonzero speeds: break-before-make!
    // Drop all fan relays to OFF first while preserving Q6–Q7 lighting bits.
    const uint8_t preserved = (shiftByte_ & RELAY_LIGHT_MASK) | RELAY_EMPTY_MASK;
    shiftByte_       = preserved | (FAN_SPEED_MASKS[0] & RELAY_FAN_MASK);
    currentFanSpeed_ = 0;
    pendingFanSpeed_ = spd;
    deadTimeStartMs_ = millis();
    inDeadTime_      = true;
    writeShiftRegister(shiftByte_);
}

void RelayManager::writeShiftRegister(uint8_t value) {
    digitalWrite(PIN_SR_RCLK, LOW);
    shiftOut(PIN_SR_SER, PIN_SR_SRCLK, MSBFIRST, value);
    digitalWrite(PIN_SR_RCLK, HIGH);
}
