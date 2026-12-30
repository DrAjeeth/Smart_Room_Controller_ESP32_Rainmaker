#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// ============================================================================
// ESP32 Smart Room Controller — Version 1 Hardware & System Configuration
// Target: Classic ESP32-WROOM-32 | Framework: arduino-esp32 v3.x (RainMaker 4MB)
// ============================================================================

// --- 74HC595 Shift Register Pins (Output Only) ---
static constexpr uint8_t PIN_SR_RCLK  = 25; // Latch (ST_CP)
static constexpr uint8_t PIN_SR_SRCLK = 26; // Clock (SH_CP)
static constexpr uint8_t PIN_SR_SER   = 27; // Data  (DS)
static constexpr uint8_t PIN_SR_OE    = 18; // Output Enable (Active-Low, 10k pull-up to 3.3V)

// --- Latching Wall Switch Pins (Active-Low: raw LOW -> logical 1) ---
// GPIO13, 14 have existing external pull-ups; GPIO35 is input-only (external pull-up required)
static constexpr uint8_t PIN_SW_LIGHT = 13; // AC Tubelight wall switch
static constexpr uint8_t PIN_SW_BULB  = 14; // Smart Lamp wall switch
static constexpr uint8_t PIN_SW_FAN   = 35; // Ceiling Fan power wall switch (input-only)

// --- 5-Pin Discrete Fan Regulator Pins (Active-Low: raw LOW -> logical 1) ---
// GPIO39, 36 are input-only with NO internal pull-ups (external pull-ups required)
// GPIO33, 17, 16 are bidirectional (INPUT_PULLUP safe alongside external pull-ups)
static constexpr uint8_t PIN_REG_S1 = 23; // Speed 1
static constexpr uint8_t PIN_REG_S2 = 39; // Speed 2 (SN, input-only, external pull-up)
static constexpr uint8_t PIN_REG_S3 = 17; // Speed 3 (external pull-up)
static constexpr uint8_t PIN_REG_S4 = 36; // Speed 4 (SP, input-only, external pull-up)
static constexpr uint8_t PIN_REG_S5 = 16; // Speed 5 (external pull-up)

// --- Version 2 & Future Reserved Pins (DO NOT ALLOCATE IN V1) ---
// TM1637 HH:MM clock: GPIO21 (CLK), GPIO22 (DIO)
// V2 sensors/UI: GPIO32 (IR RX), GPIO34 (LDR), GPIO19 (IR TX), GPIO4 (Touch T0), GPIO23 (spare w/ ext pull-up)

// --- 74HC595 Relay Output Bit Mapping (Active-Low: 0 = ON, 1 = OFF) ---
// Q0 = EMPTY, Q1 = R1, Q2 = R2, Q3 = R3, Q4 = R4, Q5 = EMPTY, Q6 = BULB, Q7 = LIGHT
static constexpr uint8_t RELAY_ALL_OFF     = 0xFF;
static constexpr uint8_t RELAY_BULB_BIT    = 6;    // Q6: Smart Lamp
static constexpr uint8_t RELAY_LIGHT_BIT   = 7;    // Q7: AC Tubelight
static constexpr uint8_t RELAY_EMPTY_MASK  = 0x21; // Q0, Q5 are EMPTY (always kept HIGH / OFF)
static constexpr uint8_t RELAY_LIGHT_MASK  = 0xC0; // Q6–Q7 (Bulb, Light)
static constexpr uint8_t RELAY_FAN_MASK    = 0x1E; // Q1–Q4 (R1..R4)

// Active-low fan relay masks (Q4=R4, Q3=R3, Q2=R2, Q1=R1; masked with RELAY_FAN_MASK)
// Speed 0: None    -> 1111 1111 -> 0xFF
// Speed 1: R2      -> 1111 1011 -> 0xFB
// Speed 2: R1      -> 1111 1101 -> 0xFD
// Speed 3: R1 + R3 -> 1111 0101 -> 0xF5
// Speed 4: R1 + R2 -> 1111 1001 -> 0xF9
// Speed 5: R4      -> 1110 1111 -> 0xEF
static constexpr uint8_t FAN_SPEED_MASKS[6] = {
    0xFF, // Speed 0 (OFF)
    0xFB, // Speed 1 (R2)
    0xFD, // Speed 2 (R1)
    0xF5, // Speed 3 (R1 + R3)
    0xF9, // Speed 4 (R1 + R2)
    0xEF  // Speed 5 (R4)
};

// --- Timing Constants (Non-Blocking millis()) ---
static constexpr uint32_t SWITCH_DEBOUNCE_MS   = 30;  // Latching wall switch debounce
static constexpr uint32_t REGULATOR_SETTLE_MS  = 80;  // Whole 5-bit pattern settle (bridges 00000 BBM gap)
static constexpr uint32_t RELAY_DEADTIME_MS    = 40;  // Break-before-make dead-time between fan speeds
static constexpr uint32_t NVS_SAVE_DEBOUNCE_MS = 250; // Coalesce rapid changes before NVS commit

// --- RainMaker Classic Configuration ---
static constexpr const char* RM_NODE_NAME        = "Smart Room Controller";
static constexpr const char* RM_NODE_TYPE        = "Smart Room";
static constexpr const char* RM_DEV_LIGHT_NAME   = "Tubelight";
static constexpr const char* RM_DEV_BULB_NAME    = "Smart Lamp";
static constexpr const char* RM_DEV_FAN_NAME     = "Ceiling Fan";
static constexpr const char* RM_POP              = "abcd1234"; // Change before deployment
static constexpr const char* RM_SERVICE_NAME_PFX = "AJMO_";

// --- NVS Storage Namespace & Keys ---
static constexpr const char* NVS_NAMESPACE     = "smartroom";
static constexpr const char* NVS_KEY_LIGHT     = "light";
static constexpr const char* NVS_KEY_BULB      = "bulb";
static constexpr const char* NVS_KEY_FAN_PWR   = "fan_pwr";
static constexpr const char* NVS_KEY_FAN_SPEED = "fan_spd";
static constexpr const char* NVS_KEY_FAN_LAST  = "fan_last";

// --- Boot Defaults (used only on first boot before NVS is populated) ---
static constexpr bool    DEFAULT_LIGHT_POWER     = false;
static constexpr bool    DEFAULT_BULB_POWER      = false;
static constexpr bool    DEFAULT_FAN_POWER       = false;
static constexpr uint8_t DEFAULT_FAN_LAST_SPEED  = 3;

#endif // CONFIG_H
