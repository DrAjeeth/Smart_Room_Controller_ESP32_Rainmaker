// ============================================================================
// ESP32 Smart Room Controller — Version 2
// V1: AC Tubelight (Q7), Smart Lamp (Q6), 5-Speed Ceiling Fan (Q1–Q4)
// V2: TM1637 12-hr IST Clock (21/22), DHT22 (33), TTP223 Double-Tap (4)
// Platform: Classic ESP32-WROOM-32 | arduino-esp32 v3.x | RainMaker 4MB No OTA
// ============================================================================

#include <Arduino.h>
#include "config.h"
#include "app_state.h"
#include "relay_manager.h"
#include "input_manager.h"
#include "storage_manager.h"
#include "rainmaker_manager.h"
#include "clock_manager.h"
#include "dht_manager.h"
#include "touch_manager.h"

struct SceneSnapshot {
    bool     valid;
    AppState savedState;
};

static AppState         g_state{};
static SceneSnapshot    g_snapshot{};
static RelayManager     g_relays;
static InputManager     g_inputs;
static StorageManager   g_storage;
static RainMakerManager g_rainmaker;
static ClockManager     g_clock;
static DhtManager       g_dht;
static TouchManager     g_touch;

// --- Unified State Mutators (Local + Cloud share identical rules) ---

static void invalidateSnapshot() {
    if (g_snapshot.valid) {
        g_snapshot.valid = false;
        Serial.println("[Touch] All-OFF restore snapshot invalidated.");
    }
}

static void applyLightState(bool on, bool reportCloud) {
    invalidateSnapshot();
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
    invalidateSnapshot();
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
    invalidateSnapshot();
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
    invalidateSnapshot();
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

// --- TTP223 Double-Tap All-OFF & Snapshot Restore ---

static void onTouchDoubleTap() {
    if (g_snapshot.valid) {
        // Restore previous state
        g_state          = g_snapshot.savedState;
        g_snapshot.valid = false;

        g_relays.setLight(g_state.lightPower);
        g_relays.setBulb(g_state.bulbPower);
        g_relays.setFanSpeed(g_state.fanSpeed);
        g_storage.markDirty();
        g_rainmaker.syncState(g_state);

        Serial.printf("[Touch] Restored snapshot: Light=%d Bulb=%d FanPwr=%d FanSpd=%u\n",
                      g_state.lightPower, g_state.bulbPower, g_state.fanPower, g_state.fanSpeed);
        return;
    }

    // Only capture snapshot & turn All-OFF if at least one appliance is currently ON
    if (!g_state.lightPower && !g_state.bulbPower && !g_state.fanPower) {
        Serial.println("[Touch] Double-tap ignored (all appliances already OFF, no snapshot).");
        return;
    }

    g_snapshot.savedState = g_state;
    g_snapshot.valid      = true;

    g_state.lightPower = false;
    g_state.bulbPower  = false;
    g_state.fanPower   = false;
    g_state.fanSpeed   = 0; // Preserves g_state.lastNonZeroSpeed

    g_relays.setLight(false);
    g_relays.setBulb(false);
    g_relays.setFanSpeed(0);
    g_storage.markDirty();
    g_rainmaker.syncState(g_state);

    Serial.println("[Touch] Double-tap -> All OFF (snapshot saved).");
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
    applyFanPower(on, true);
}

static void onCloudFanSpeedSet(uint8_t spd) {
    applyFanSpeed(spd, true);
}

// --- Arduino Entry Points ---

void setup() {
    Serial.begin(115200);
    Serial.println("\n[Boot] ESP32 Smart Room Controller V2 starting...");

    // 1. Hold OE HIGH, shift 0xFF (all relays OFF), then enable OE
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

    // 5. Initialize V2 peripherals (non-blocking)
    g_clock.begin();
    g_dht.begin();
    g_touch.begin();

    // 6. Start RainMaker Classic (local inputs, clock, DHT, touch remain 100% functional offline)
    RainMakerCallbacks rmCb{};
    rmCb.onLightSet    = onCloudLightSet;
    rmCb.onBulbSet     = onCloudBulbSet;
    rmCb.onFanPowerSet = onCloudFanPowerSet;
    rmCb.onFanSpeedSet = onCloudFanSpeedSet;
    g_rainmaker.begin(g_state, rmCb);
}

void loop() {
    // Non-blocking V1 inputs (latching wall switches + 5-pin regulator)
    InputCallbacks inCb{};
    inCb.onLightSwitchToggle = onLightSwitchToggle;
    inCb.onBulbSwitchToggle  = onBulbSwitchToggle;
    inCb.onFanSwitchToggle   = onFanSwitchToggle;
    inCb.onFanRegulatorSpeed = onFanRegulatorSpeed;
    g_inputs.update(inCb);

    // Non-blocking V2 TTP223 double-tap touch
    g_touch.update(onTouchDoubleTap);

    // Non-blocking break-before-make relay dead-time completion
    g_relays.update();

    // Non-blocking V2 TM1637 12-hr IST clock
    g_clock.update();

    // Non-blocking V2 DHT22 temperature/humidity read & RainMaker report
    float tempC = 0.0f;
    float humPct = 0.0f;
    if (g_dht.update(tempC, humPct)) {
        Serial.printf("[DHT22] Temp=%.1fC, Humidity=%.1f%%\n", tempC, humPct);
        g_rainmaker.syncClimate(tempC, humPct);
    }

    // Coalesced NVS persistence writes
    g_storage.update(g_state);
}
