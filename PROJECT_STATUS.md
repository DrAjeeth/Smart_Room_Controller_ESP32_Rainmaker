# ESP32 Smart Room Controller — Project Status

**Current Phase:** Version 2 Implemented & Compiled (`v2-dev` branch, ready for bench testing)  
**Target Hardware:** 38-Pin ESP32-WROOM-32 + 74HC595 + 8-Channel Active-Low Relay Board  
**Canonical Spec:** `SPEC_V2.md` (V1 archived on `main` @ `v1.0-stable`, `releases/v1.0-stable.bin`)

---

## 1. Confirmed Requirements (Version 1)
- **Appliances:** AC Tubelight (Light), Smart Lamp (Bulb), 5-Speed Ceiling Fan.
- **Physical Inputs:**
  - 3x Strata latching wall switches (`GPIO34`, `GPIO35`, `GPIO36`), active-low, toggle on every debounced edge (`HIGH->LOW` and `LOW->HIGH`).
  - 1x 5-pin discrete manual fan regulator (`GPIO39`, `GPIO32`, `GPIO33`, `GPIO13`, `GPIO14`), active-low, break-before-make, debounced as a 5-bit unit.
- **Relay Output:** 74HC595 shift register (`SER=GPIO27`, `SRCLK=GPIO26`, `RCLK=GPIO25`), active-low (`0xFF` = all OFF). Only `relay_manager` writes to the 74HC595.
- **Local Independence:** Full operation of wall switches and fan regulator with zero Wi-Fi or RainMaker cloud connectivity.
- **State Persistence:** NVS restoration on boot for Tubelight, Smart Lamp, and Fan (power + speed) without boot-time switch/regulator positions overriding saved NVS state.
- **Version 2 Hooks (Deferred):** Keep `GPIO21`, `GPIO22` (TM1637 HH:MM clock) and `GPIO16`/`GPIO17` (DHT22) unallocated in V1.

---

## 2. Pinned Framework & Platform Decisions
- **Framework:** `arduino-esp32` **v3.x** (e.g., `v3.1.x`–`v3.3.x`, ESP-IDF v5.x base) in Arduino IDE.
- **RainMaker Stack:** **ESP RainMaker Classic** using the bundled `RainMaker` library (`espressif/esp_rainmaker` `v1.5.0`–`v1.5.2`) and `RainMaker 4MB` flash partition scheme.
- **Execution Model:** Non-blocking `millis()` state machines, watchdog-safe, no unnecessary FreeRTOS tasks.

---

## 3. GPIO & Relay Verification Table

### Version 1 GPIOs (38-Pin ESP32 Board)
| Function | GPIO | Direction | Pull-Up | Notes / Validation |
| :--- | :--- | :--- | :--- | :--- |
| 74HC595 `RCLK` (Latch) | `GPIO25` | Output | N/A | Fixed, no boot strapping conflict |
| 74HC595 `SRCLK` (Clock) | `GPIO26` | Output | N/A | Fixed, no boot strapping conflict |
| 74HC595 `SER` (Data) | `GPIO27` | Output | N/A | Fixed, no boot strapping conflict |
| 74HC595 `OE` (Active-Low) | `GPIO18` | Output | **10kΩ to 3.3V** | Holds relays Hi-Z until `0xFF` latched |
| Wall Switch 1 (Tubelight) | `GPIO13` | Input | External + `INPUT_PULLUP` | Active-low latching (avoid JTAG) |
| Wall Switch 2 (Smart Lamp) | `GPIO14` | Input | External + `INPUT_PULLUP` | Active-low latching (avoid JTAG) |
| Wall Switch 3 (Fan Power) | `GPIO35` | Input-only | **External Required** | Active-low latching; no internal pull-up |
| Fan Regulator Speed 1 | `GPIO23` | Input | External + `INPUT_PULLUP` | Active-low; existing external pull-up |
| Fan Regulator Speed 2 | `GPIO39` | Input-only | **External Required** | `SN`, active-low; no internal pull-up |
| Fan Regulator Speed 3 | `GPIO17` | Input | External + `INPUT_PULLUP` | Active-low; safe (no PSRAM on WROOM-32) |
| Fan Regulator Speed 4 | `GPIO36` | Input-only | **External Required** | `SP`, active-low; no internal pull-up |
| Fan Regulator Speed 5 | `GPIO16` | Input | External + `INPUT_PULLUP` | Active-low; safe (no PSRAM on WROOM-32) |

### Version 2 & Version 3 Roadmap (Confirmed Hardware & Features)
| Version | Feature / Sensor | GPIO / Details |
| :--- | :--- | :--- |
| **V2** | **TM1637 Clock** | `GPIO21` (`CLK`), `GPIO22` (`DIO`) — 12-hr IST, `06:00–21:00` brightness `4`, `21:00–06:00` brightness `1`, colon blink `1s ON / 1s OFF` |
| **V2** | **DHT22 Sensor** | `GPIO33` — Temperature & Humidity to RainMaker |
| **V2** | **TTP223 Touch Module** | `GPIO4` — Double-tap All-OFF + snapshot restore (invalidated by any manual/app change) |
| **V3** | **IR & LDR** | `GPIO32` (IR RX), `GPIO19` (IR TX), `GPIO34` (LDR) |
| **V3** | **Clock Controls & Timer** | RainMaker brightness slider, colon blink toggle, and timer |

### 74HC595 Relay Output Map (Confirmed, Active-Low: `0` = ON, `1` = OFF, `0xFF` = All OFF)
| Bit | Relay / Load | Notes |
| :--- | :--- | :--- |
| `Q0` | Empty | Unallocated in V1 (kept `1` / OFF) |
| `Q1` | `R1` (Fan Relay 1) | Controlled exclusively by `relay_manager` |
| `Q2` | `R2` (Fan Relay 2) | Controlled exclusively by `relay_manager` |
| `Q3` | `R3` (Fan Relay 3) | Controlled exclusively by `relay_manager` |
| `Q4` | `R4` (Fan Relay 4) | Controlled exclusively by `relay_manager` |
| `Q5` | Empty | Unallocated in V1 (kept `1` / OFF) |
| `Q6` | Bulb (Smart Lamp) | Active-low (`~(1 << 6)` when ON) |
| `Q7` | Light (AC Tubelight) | Active-low (`~(1 << 7)` when ON) |

### Fan Relay Mapping (`Q1–Q4` -> `R1–R4`, Active-Low)
| Speed | 5-Bit Regulator Pattern | Active Relays | Full Byte Mask (`& 0x1E` applied) |
| :--- | :--- | :--- | :--- |
| 0 (OFF) | `00000` | None | `0xFF` (`0x1E`) |
| 1 | `10000` | `R2` (`Q2`) | `0xFB` |
| 2 | `01000` | `R1` (`Q1`) | `0xFD` |
| 3 | `00100` | `R1 + R3` (`Q1 + Q3`) | `0xF5` |
| 4 | `00010` | `R1 + R2` (`Q1 + Q2`) | `0xF9` |
| 5 | `00001` | `R4` (`Q4`) | `0xEF` |

---

## 4. Open Questions / Unconfirmed Assumptions
1. **Hardware Mapping:** None — full `Q0–Q7` 74HC595 mapping confirmed by user.
2. **Default Timing Constants (configurable in `config.h`):**
   - `SWITCH_DEBOUNCE_MS = 30 ms`
   - `REGULATOR_SETTLE_MS = 80 ms` (bridges mechanical break-before-make `00000` gaps)
   - Relay break-before-make dead-time = `40 ms`

---

## 5. Completed Files & Test Results
- `PROJECT_STATUS.md` — Updated with bench-test findings and link to `TROUBLESHOOTING.md`.
- `TROUBLESHOOTING.md` — Complete error & fix log (compile, provisioning, TLS heap, `Fan` `LoadProhibited` panic, `GPIO18` HAL error, and bench-test diagnostics).
- `firmware/smart_room_controller/config.h` — Pinout, `Q0–Q7` active-low relay masks, timing constants, RainMaker/NVS keys, V2 reserved pin comments.
- `firmware/smart_room_controller/app_state.h` — Shared `AppState` struct (`lightPower`, `bulbPower`, `fanPower`, `fanSpeed`, `lastNonZeroSpeed`).
- `firmware/smart_room_controller/relay_manager.h` / `.cpp` — Sole 74HC595 owner, `0xFF` all-OFF init, `Q0–Q3` lighting isolation, non-blocking break-before-make fan speed dead-time.
- `firmware/smart_room_controller/input_manager.h` / `.cpp` — Active-low normalization, external/internal pull-up rules, both-edge latching wall switch debounce, whole 5-bit `REGULATOR_SETTLE_MS` fan regulator decoder, boot baseline capture.
- `firmware/smart_room_controller/storage_manager.h` / `.cpp` — NVS persistence (`Preferences`) with coalesced changed-only writes and state sanitization.
- `firmware/smart_room_controller/rainmaker_manager.h` / `.cpp` — ESP RainMaker Classic (`RMaker.h`, `WiFiProv.h`, `LightBulb` x2, `Fan` with `0–5` `Speed` slider, BLE provisioning).
- `firmware/smart_room_controller/smart_room_controller.ino` — Top-level non-blocking coordinator integrating NVS boot restoration, local-independent input callbacks, and cloud sync.
- `firmware/smart_room_controller/clock_manager.h` / `.cpp` — V2 TM1637 12-hr IST clock (`GPIO21/22`, `06:00–21:00` brightness `4`, `21:00–06:00` brightness `1`, `1s ON / 1s OFF` colon blink, `--:--` pre-sync).
- `firmware/smart_room_controller/dht_manager.h` / `.cpp` — V2 non-blocking `DHT22` reader (`GPIO33`, `10s` poll, delta/60s RainMaker sync).
- `firmware/smart_room_controller/touch_manager.h` / `.cpp` — V2 `TTP223` double-tap detector (`GPIO4`, `400 ms` window).
- `platformio.ini` — Updated for V2 (`TM1637`, `DHT sensor library`, `Adafruit Unified Sensor`, `rainmaker_4MB_no_ota.csv`).
- **Test Results:**
  - **V2 PlatformIO Compile Check:** **PASSED** (`pio run`, 91.38s, zero errors; RAM `20.0%`, Flash `50.2%` / `2,028,921` bytes).
  - **Bench Test (Current):**
    - Crash-free boot and local operation confirmed.
    - All 3 latching wall switches (Tubelight, Smart Lamp, Fan) toggle cleanly.
    - Fan regulator Speeds 2, 3, 4, 5, and 0 decode cleanly; **Speed 1 (`GPIO 33`)** did not trigger (likely conflict with pre-wired DHT on `GPIO 33` or wiring).
    - **All relays stayed OFF** despite state changes (check `74HC595` `OE`/`GPIO 18`, `SER/SRCLK/RCLK`, and relay board `5V`/`JD-VCC` supply).
    - `mbedtls_ssl_setup -0x7F00` still appeared once right at `Provisioning ended` due to simultaneous BLE+TLS heap; rebooting without BLE provisioning avoids BLE heap overlap.

---

## 6. Next Step
Flash to ESP32-WROOM-32 (`pio run -t upload && pio device monitor`) or Arduino IDE (`RainMaker 4MB No OTA` partition scheme) and run bench tests for latching switches, 5-pin regulator, break-before-make relays, NVS power-loss restoration, and RainMaker app sync.
