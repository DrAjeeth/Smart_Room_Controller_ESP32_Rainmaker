// ============================================================================
// ESP32 Smart Room Controller — Version 1
// Appliances: AC Tubelight (Q0), Smart Lamp (Q1), 5-Speed Ceiling Fan (Q4–Q7)
// Platform:   Classic ESP32-WROOM-32 | arduino-esp32 v3.x | RainMaker 4MB
// ============================================================================

#include <Arduino.h>
#include "config.h"
#include "app_state.h"
#include "relay_manager.h"
#include "input_manager.h"
#include "storage_manager.h"
#include "rainmaker_manager.h"

static AppState         g_state{};
static RelayManager     g_relays;
static InputManager     g_inputs;
static StorageManager   g_storage;
static RainMakerManager g_rainmaker;

// --- Unified State Mutators (Local + Cloud share identical rules) ---

static void applyLightState(bool on, bool reportCloud) {
    if (g_state.lightPower == on) {
        return;
    }
    g_state.lightPower = on;
    g_relays.setLight(g_state.lightPower);
    g_storage.markDirty();
    if (reportCloud) {
        g_rainmaker.syncState(g_state);
    }
    Serial.printf("[State] Tubelight -> %s\n", g_state.lightPower ? "ON" : "OFF");
}

static void applyBulbState(bool on, bool reportCloud) {
    if (g_state.bulbPower == on) {
        return;
    }
    g_state.bulbPower = on;
    g_relays.setBulb(g_state.bulbPower);
    g_storage.markDirty();
    if (reportCloud) {
        g_rainmaker.syncState(g_state);
    }
    Serial.printf("[State] Smart Lamp -> %s\n", g_state.bulbPower ? "ON" : "OFF");
}

static void applyFanPower(bool on, bool reportCloud) {
    if (on) {
        const uint8_t targetSpeed = (g_state.lastNonZeroSpeed >= 1 && g_state.lastNonZeroSpeed <= 5)
                                        ? g_state.lastNonZeroSpeed
                                        : DEFAULT_FAN_LAST_SPEED;
        g_state.fanPower = true;
        g_state.fanSpeed = targetSpeed;
    } else {
        // Turning fan OFF preserves lastNonZeroSpeed (1..5)
        g_state.fanPower = false;
        g_state.fanSpeed = 0;
    }

    g_relays.setFanSpeed(g_state.fanSpeed);
    g_storage.markDirty();
    if (reportCloud) {
        g_rainmaker.syncState(g_state);
    }
    Serial.printf("[State] Fan -> %s (speed=%u, last=%u)\n",
                  g_state.fanPower ? "ON" : "OFF", g_state.fanSpeed, g_state.lastNonZeroSpeed);
}

static void applyFanSpeed(uint8_t spd, bool reportCloud) {
    if (spd > 5) {
        spd = 5;
    }

    if (spd == 0) {
        // Slider 0 or regulator 00000 = OFF, preserving lastNonZeroSpeed
        g_state.fanPower = false;
        g_state.fanSpeed = 0;
    } else {
        g_state.fanPower         = true;
        g_state.fanSpeed         = spd;
        g_state.lastNonZeroSpeed = spd;
    }

    g_relays.setFanSpeed(g_state.fanSpeed);
    g_storage.markDirty();
    if (reportCloud) {
        g_rainmaker.syncState(g_state);
    }
    Serial.printf("[State] Fan -> %s (speed=%u, last=%u)\n",
                  g_state.fanPower ? "ON" : "OFF", g_state.fanSpeed, g_state.lastNonZeroSpeed);
}

// --- Local Input Callbacks (work independently of Wi-Fi / Cloud) ---

static void onLightSwitchToggle() {
    applyLightState(!g_state.lightPower, true);
}

static void onBulbSwitchToggle() {
    applyBulbState(!g_state.bulbPower, true);
}

static void onFanSwitchToggle() {
    applyFanPower(!g_state.fanPower, true);
}

static void onFanRegulatorSpeed(uint8_t speed) {
    // Only fires on a NEW settled physical regulator movement.
    // If RainMaker turned fan OFF while regulator stayed at a nonzero position,
    // the fan stays OFF until this callback fires from an actual movement.
    applyFanSpeed(speed, true);
}

// --- RainMaker Cloud Callbacks (never alter wall switch or regulator baselines) ---

static void onCloudLightSet(bool on) {
    applyLightState(on, false);
}

static void onCloudBulbSet(bool on) {
    applyBulbState(on, false);
}

static void onCloudFanPowerSet(bool on) {
    applyFanPower(on, true); // Keep app Power toggle and Speed slider in sync
}

static void onCloudFanSpeedSet(uint8_t spd) {
    applyFanSpeed(spd, true); // Keep app Speed slider and Power toggle in sync
}

// --- Arduino Entry Points ---

void setup() {
    Serial.begin(115200);
    Serial.println("\n[Boot] ESP32 Smart Room Controller V1 starting...");

    // 1. Force all relays OFF immediately via 74HC595
    g_relays.begin();

    // 2. Restore saved appliance states from NVS
    g_storage.begin(g_state);

    // 3. Capture initial wall switch and 5-pin regulator baselines (does NOT override NVS)
    g_inputs.begin();

    // 4. Apply restored NVS states to relays
    g_relays.setLight(g_state.lightPower);
    g_relays.setBulb(g_state.bulbPower);
    g_relays.setFanSpeed(g_state.fanSpeed);

    Serial.printf("[Boot] Restored: Light=%d Bulb=%d FanPwr=%d FanSpd=%u FanLast=%u\n",
                  g_state.lightPower, g_state.bulbPower, g_state.fanPower,
                  g_state.fanSpeed, g_state.lastNonZeroSpeed);

    // 5. Start RainMaker Classic (local inputs remain 100% functional if offline)
    RainMakerCallbacks rmCb{};
    rmCb.onLightSet    = onCloudLightSet;
    rmCb.onBulbSet     = onCloudBulbSet;
    rmCb.onFanPowerSet = onCloudFanPowerSet;
    rmCb.onFanSpeedSet = onCloudFanSpeedSet;
    g_rainmaker.begin(g_state, rmCb);
}

void loop() {
    // Non-blocking local inputs (latching wall switches + 5-pin regulator)
    InputCallbacks inCb{};
    inCb.onLightSwitchToggle = onLightSwitchToggle;
    inCb.onBulbSwitchToggle  = onBulbSwitchToggle;
    inCb.onFanSwitchToggle   = onFanSwitchToggle;
    inCb.onFanRegulatorSpeed = onFanRegulatorSpeed;
    g_inputs.update(inCb);

    // Non-blocking break-before-make relay dead-time completion
    g_relays.update();

    // Coalesced NVS persistence writes
    g_storage.update(g_state);
}
