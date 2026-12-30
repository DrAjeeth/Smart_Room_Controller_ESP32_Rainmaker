# ESP32 Smart Room Controller — Version 2 Specification (`SPEC_V2.md`)

**Branch:** `v2-dev` (branched from `main` / `v1.0-stable`)  
**Target Hardware:** 38-Pin ESP32-WROOM-32 + 74HC595 + 8-Channel Active-Low Relay Board  
**Toolchain:** `pioarduino` (`platform-espressif32 v55.03.37`, `arduino-esp32 v3.x`, `rainmaker_4MB_no_ota.csv`)

---

## 1. Version 1 Baseline (Preserved Unchanged)
All V1 functionality from `v1.0-stable` remains mandatory and locally independent (zero Wi-Fi/cloud dependency):
- **74HC595 Output (`SER=GPIO27`, `SRCLK=GPIO26`, `RCLK=GPIO25`, `OE=GPIO18` w/ 10 kΩ pull-up):**
  - `Q0` = Empty | `Q1` = `R1` | `Q2` = `R2` | `Q3` = `R3` | `Q4` = `R4` | `Q5` = Empty | `Q6` = Bulb | `Q7` = Light
- **Wall Switches (Active-Low Latching, Both-Edge Toggle):** `GPIO13` (Light), `GPIO14` (Bulb), `GPIO35` (Fan)
- **5-Pin Fan Regulator (Active-Low, Whole-Unit `REGULATOR_SETTLE_MS`):**
  - `S1=GPIO23`, `S2=GPIO39`, `S3=GPIO17`, `S4=GPIO36`, `S5=GPIO16`
  - Speed 1=`R2`, Speed 2=`R1`, Speed 3=`R1+R3`, Speed 4=`R1+R2`, Speed 5=`R4`
- **NVS Persistence & RainMaker Classic:** Restores Light, Bulb, Fan power/speed/`lastNonZeroSpeed`; `AJMO_` BLE provisioning + QR code.

---

## 2. Version 2 Additions

### 2.1 TM1637 4-Digit 7-Segment Digital Clock
| Parameter | Specification |
| :--- | :--- |
| **CLK Pin** | `GPIO21` |
| **DIO Pin** | `GPIO22` |
| **Time Format** | 12-hour **IST** (`UTC+05:30` via NTP + RainMaker TZ service) |
| **Colon (`:`) Behavior** | Blinking: `1s ON / 1s OFF` (`0.5 Hz` cycle, 50% duty cycle for display longevity) |
| **Daytime Brightness** | `4` (`06:00` to `20:59` IST) |
| **Nighttime Brightness** | `1` (`21:00` to `05:59` IST) |
| **Pre-Sync Display** | `--:--` (or `12:00` placeholder — TBD in V2 review) until valid SNTP/RTC time |

### 2.2 DHT22 Temperature & Humidity Sensor
| Parameter | Specification |
| :--- | :--- |
| **Data Pin** | `GPIO33` (bidirectional, supports `INPUT_PULLUP` / external pull-up) |
| **Sensor Model** | `DHT22` (AM2302) |
| **Polling Interval** | Non-blocking `millis()` read every `5000–10000 ms` (respecting DHT22 2s minimum) |
| **RainMaker Integration** | `TemperatureSensor` device (`Temperature` °C) + `Humidity` (%) parameter |
| **Fault Handling** | Ignore `NaN` reads without blocking `loop()` or overwriting last valid reading |

### 2.3 TTP223 Touch Input (Double-Tap Scene)
| Parameter | Specification |
| :--- | :--- |
| **Signal Pin** | `GPIO4` (digital touch input from TTP223 module) |
| **Active Polarity** | Active-HIGH (standard TTP223 default, configurable in `config.h`) |
| **Double-Tap Window** | Two taps within `400 ms` (non-blocking state machine) |
| **Action 1 (All-OFF)** | Turns **Light, Bulb, and Fan** OFF; saves pre-OFF snapshot (`lightPower`, `bulbPower`, `fanPower`, `fanSpeed`, `lastNonZeroSpeed`) and marks `snapshotValid = true` |
| **Action 2 (Restore)** | A second double-tap while `snapshotValid == true` restores all appliances to the saved snapshot and clears `snapshotValid = false` |
| **Snapshot Invalidation** | **Any** manual wall switch, fan regulator movement, or RainMaker app change after All-OFF immediately sets `snapshotValid = false`, so the next double-tap performs All-OFF again |

---

## 3. Version 3 Reserved Pins (DO NOT ALLOCATE IN V2)
| V3 Feature | Reserved GPIO | Notes |
| :--- | :--- | :--- |
| IR Receiver | `GPIO32` | Pre-wired on board |
| IR Transmitter | `GPIO19` | Non-strapping RMT/LEDC output |
| LDR (Ambient Light) | `GPIO34` | Input-only, `ADC1_CH6`, pre-wired |
| Clock Controls & Timer | Software / RainMaker | Brightness slider, colon blink toggle, countdown timer |
