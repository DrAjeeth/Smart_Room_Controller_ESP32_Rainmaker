# ESP32 Smart Room Controller — Error & Fix Log

This document records the build and runtime errors encountered during V1 bring-up and their exact fixes.

---

## 1. Compile-Time Errors

### 1.1 `RainMakerManager` Header Type Leakage
- **Error:** `'Device' has not been declared`, `'arduino_event_t' has not been declared` when compiling `smart_room_controller.ino`.
- **Cause:** `rainmaker_manager.h` declared private `writeCallback` and `provEventCallback` methods using RainMaker/WiFi types without including `RMaker.h` / `WiFi.h`.
- **Fix:** Moved `writeCallback` and `provEventCallback` to file-local `static` functions inside `firmware/smart_room_controller/rainmaker_manager.cpp`.

### 1.2 Flash Partition Overflow on `rainmaker.csv`
- **Error:** `The program size (2048273 bytes) is greater than maximum allowed (1966080 bytes)` (`104.2%`).
- **Cause:** `arduino-esp32` v3.3.7 + RainMaker + Bluedroid BLE provisioning exceeds the 1.96 MB app slot in the dual-OTA `rainmaker.csv` 4 MB table.
- **Fix:** Switched `platformio.ini` to `board_build.partitions = rainmaker_4MB_no_ota.csv` (4.03 MB app slot; ~50.9% used). In Arduino IDE, select **Partition Scheme -> `RainMaker 4MB No OTA`**.

### 1.3 `'NETWORK_PROV_SECURITY_1' was not declared in this scope`
- **Error:** Compilation failed in Arduino IDE cores where `CONFIG_ESP_PROTOCOMM_SUPPORT_SECURITY_VERSION_1` is disabled.
- **Fix:** Guarded provisioning security in `rainmaker_manager.cpp` with `#if defined(CONFIG_ESP_PROTOCOMM_SUPPORT_SECURITY_VERSION_1) && CONFIG_ESP_PROTOCOMM_SUPPORT_SECURITY_VERSION_1` -> `NETWORK_PROV_SECURITY_1`, else `NETWORK_PROV_SECURITY_0`.

---

## 2. Provisioning & Runtime Errors

### 2.1 `security2: Failed to set salt and verifier!` (`mbedtls_mpi_read_binary() failed, returned ffffff73`)
- **Symptom:** BLE provisioning connected and immediately dropped with `protocomm_ble: Invalid content received, killing connection`.
- **Cause:** `NETWORK_PROV_SECURITY_2` expects a 16-byte SRP6a salt + 384-byte verifier struct, not a plain PoP string (`"abcd1234"`).
- **Fix:** Use `NETWORK_PROV_SECURITY_1` (in PlatformIO `arduino-esp32` 3.3.7) with PoP `"abcd1234"`, or fall back to `NETWORK_PROV_SECURITY_0` (`nullptr` PoP) if Security 1 is unavailable. Added `WiFiProv.printQR(s_serviceName, RM_POP, "ble")` and `AJMO_` prefix.

### 2.2 `Node connected to Wi-Fi without Assisted claiming. Cannot proceed to MQTT connection.`
- **Symptom:** Wi-Fi connected (`Got IP`), provisioning ended, but RainMaker refused to connect to MQTT.
- **Cause:** `WiFiProv.initProvision(NETWORK_PROV_SCHEME_BLE, NETWORK_PROV_SCHEME_HANDLER_FREE_BTDM)` was not called **before** `RMaker.start()`, so `RMaker.start()` could not register the Assisted Claiming BLE endpoint on `network_prov_mgr`.
- **Fix:** Added `WiFiProv.initProvision(...)` immediately before `RMaker.start()` in `rainmaker_manager.cpp`, and erased old NVS Wi-Fi credentials (`pio run -t erase`) before re-provisioning.

### 2.3 `[E][esp32-hal-gpio.c:181] __digitalWrite(): IO 18 is not set as GPIO. Execute digitalMode(18, OUTPUT) first.`
- **Symptom:** Logged on every boot inside `RelayManager::begin()`.
- **Cause:** `digitalWrite(PIN_SR_OE, HIGH)` was called *before* `pinMode(PIN_SR_OE, OUTPUT)` (`arduino-esp32` v3.x `periman` rejects `digitalWrite` on uninitialized pins).
- **Fix:** Called `pinMode(PIN_SR_OE, OUTPUT)` first, then `digitalWrite(PIN_SR_OE, HIGH)` in `firmware/smart_room_controller/relay_manager.cpp` (external 10 kΩ pull-up holds `OE` HIGH prior to `pinMode`).

### 2.4 `esp-tls-mbedtls: mbedtls_ssl_setup returned -0x7F00` (`MBEDTLS_ERR_SSL_ALLOC_FAILED`)
- **Symptom:** TLS handshake failed right as BLE provisioning ended.
- **Cause:** Heap pressure from simultaneous BLE + Wi-Fi + TLS + unused `enableOTA(OTA_USING_TOPICS)` on a non-OTA partition.
- **Fix:** Removed `RMaker.enableOTA(OTA_USING_TOPICS)` in `rainmaker_manager.cpp` (freeing heap/flash), and `NETWORK_PROV_SCHEME_HANDLER_FREE_BTDM` frees Bluedroid memory once provisioning completes.

### 2.5 `Guru Meditation Error: Core 1 panic'ed (LoadProhibited)` (`EXCVADDR: 0x00000000`) on MQTT Connect
- **Symptom:** Immediate crash-reboot loop as soon as Wi-Fi connected and MQTT delivered a parameter callback (`write_callback` at `RMakerDevice.cpp:15`).
- **Cause:** Bug in `arduino-esp32` `RMakerDevice.h` (`Fan::standardFanDevice`): it passes raw `priv_data` (`nullptr`) to `esp_rmaker_fan_device_create(...)` instead of `(void *)this->getDevicePrivateData()`, leaving `RMakerDevicePrivT *` as `NULL` when `addCb(writeCallback)` is called.
- **Fix:** Replaced `new Fan(...)` with `new Device(RM_DEV_FAN_NAME, ESP_RMAKER_DEVICE_FAN)` + `addNameParam()` + `addPowerParam(...)` + `esp_rmaker_device_assign_primary_param(...)` in `rainmaker_manager.cpp`, which properly registers `&this->private_data`.

---

## 3. Bench-Test Findings (Open)

### 3.1 Speed 1 Regulator (`GPIO 33`) Not Triggering
- **Symptom:** Speeds 2–5 and 0 work; Speed 1 (`GPIO 33`) never logs a state change.
- **Likely Cause:** `GPIO 33` has a pre-wired DHT sensor circuit from the previous project, or the Speed 1 regulator wire is not pulling `GPIO 33` to `GND`.
- **Next Check:** Measure `GPIO 33` voltage in Speed 1 position (must drop below `0.8V`), or reassign Speed 1 to spare `GPIO 23` (which already has an external pull-up).

### 3.2 All Relays Stay OFF Despite State Changes
- **Symptom:** Serial prints `[State] Smart Lamp -> ON` / `Tubelight -> ON` / `Fan -> ON`, but no relay clicks.
- **Likely Causes:** `74HC595` `OE` (Pin 13 / `GPIO 18`) stuck HIGH, `SER/SRCLK/RCLK` (`27/26/25`) wiring mismatch, `74HC595` `VCC`/`GND` missing, or relay board `5V`/`JD-VCC` jumper/power missing.
