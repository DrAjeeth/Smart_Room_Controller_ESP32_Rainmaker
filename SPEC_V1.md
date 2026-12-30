# ESP32 Smart Room Controller — Technical Specification (Version 1 + Version 2 Hooks)

## 1. System Overview & Phased Roadmap
- **Target MCU:** ESP32-WROOM-32 (standard 38-pin development board)
- **Preferred IDE / Toolchain:** Arduino IDE (exact ESP32 Arduino core & RainMaker API to be pinned in Phase 1)
- **Output Interface:** 8-channel optocoupler relay board (active-low) driven directly via 74HC595 shift register (no intermediate transistor driver stage)

### Version 1 Appliances (Active Build)
1. **AC Tubelight (Light):** ON/OFF control via RainMaker Switch + latching wall switch (`GPIO34`). Restores previous state on power loss.
2. **Smart Lamp (Bulb):** ON/OFF control via RainMaker Switch + latching wall switch (`GPIO35`). No dimming in V1. Restores previous state on power loss.
3. **Ceiling Fan:** OFF + 5 speed steps (`1–5`) via RainMaker Fan/Slider + latching wall switch (`GPIO36`) + 5-pin discrete break-before-make manual regulator (`GPIO39`, `GPIO32`, `GPIO33`, `GPIO13`, `GPIO14`). Restores previous power and speed on power loss.

### Version 2 Appliances (Deferred — Reserve Hooks Only)
4. **Digital Clock:** TM1637 4-digit `HH:MM` display (`GPIO21` CLK, `GPIO22` DIO), NTP sync (`Asia/Kolkata`), blinking colon, NVS brightness (`0–7`, default `2`).
5. **Environmental Sensor:** DHT22 (`GPIO16` or `GPIO17`), 30 s read interval, 60 s minimum RainMaker report interval, thresholds `0.5 °C` / `3% RH`.

---

## 2. Confirmed Input Electrical Behaviour

### 2.1 Active-Low Normalization
All physical switches and regulator inputs are active-low (pulled up externally or internally; asserted = `LOW`, inactive = `HIGH`). Normalize immediately upon reading:

```cpp
// Raw electrical LOW means logical/asserted 1.
// Raw electrical HIGH means logical/inactive 0.
bool logicalBit = (digitalRead(pin) == LOW);
```

All signals entering ESP32 GPIOs must be 3.3V-safe.

### 2.2 Latching Wall Switches (Event-Based Toggles)
- Detect both stable transitions (`HIGH -> LOW` and `LOW -> HIGH`) using nonblocking debounce (initial default: `50 ms`, configurable).
- Each debounced edge toggles the appliance's logical state once.
- Never treat the switch's static level as the desired ON/OFF state.
- Record boot GPIO levels as baselines without firing toggle events.
- RainMaker state changes must never modify stored physical input baselines or synthesize switch events.

---

## 3. GPIO Allocation Map

| Function | ESP32 GPIO | Direction | Phase | Hardware / Pull-Up Requirement |
|---|---:|---|---|---|
| 74HC595 SER | GPIO27 | Output | V1 | Shift register serial data |
| 74HC595 SRCLK | GPIO26 | Output | V1 | Shift register clock |
| 74HC595 RCLK | GPIO25 | Output | V1 | Shift register storage latch |
| Tubelight (Light) wall switch | GPIO34 | Input | V1 | Input-only; **requires external pull-up** |
| Smart-lamp (Bulb) wall switch | GPIO35 | Input | V1 | Input-only; **requires external pull-up** |
| Fan ON/OFF wall switch | GPIO36 | Input | V1 | Input-only; **requires external pull-up** |
| Fan regulator — Speed 1 (MSB) | GPIO39 | Input | V1 | Input-only; **requires external pull-up** |
| Fan regulator — Speed 2 | GPIO32 | Input | V1 | Supports internal `INPUT_PULLUP` |
| Fan regulator — Speed 3 | GPIO33 | Input | V1 | Supports internal `INPUT_PULLUP` |
| Fan regulator — Speed 4 | GPIO13 | Input | V1 | Supports internal `INPUT_PULLUP` |
| Fan regulator — Speed 5 (LSB) | GPIO14 | Input | V1 | Supports internal `INPUT_PULLUP` |
| *Reserved: TM1637 CLK* | *GPIO21* | *Output* | *V2* | *Keep unallocated in V1* |
| *Reserved: TM1637 DIO* | *GPIO22* | *Output* | *V2* | *Keep unallocated in V1* |
| *Reserved: DHT22 DATA* | *GPIO16 or GPIO17* | *Input* | *V2* | *Keep unallocated in V1* |

**GPIO Guardrails:** Do not use flash pins (`GPIO6–GPIO11`), avoid strapping pins (`GPIO0`, `GPIO2`, `GPIO5`, `GPIO12`, `GPIO15`) for external inputs, and keep UART0 (`GPIO1`, `GPIO3`) free for Serial debugging.

---

## 4. Fan Regulator 5-Pin Logical Mapping

Bit assembly order: `(S1 << 4) | (S2 << 3) | (S3 << 2) | (S4 << 1) | S5`.

| Fan Speed | Normalized Pattern `(S1 S2 S3 S4 S5)` | Raw GPIO Levels `(39, 32, 33, 13, 14)` |
|---:|:---:|:---:|
| 0 (OFF) | `00000` | `HIGH HIGH HIGH HIGH HIGH` |
| 1 | `10000` | `LOW  HIGH HIGH HIGH HIGH` |
| 2 | `01000` | `HIGH LOW  HIGH HIGH HIGH` |
| 3 | `00100` | `HIGH HIGH LOW  HIGH HIGH` |
| 4 | `00010` | `HIGH HIGH HIGH LOW  HIGH` |
| 5 | `00001` | `HIGH HIGH HIGH HIGH LOW` |

### Break-Before-Make Regulator Sampling & Settling Rules
- **Confirmed hardware behaviour:** The rotary regulator is **break-before-make with a delay** when stepping between positions, meaning all 5 pins momentarily read `HIGH` (`00000`) while the wiper travels between contacts.
- Sample all 5 pins together and debounce the complete 5-bit pattern as a single unit.
- Use a dedicated, configurable whole-pattern settling interval (`REGULATOR_SETTLE_MS`, e.g., `120–150 ms`, tuned longer than the wiper travel gap) so transient `00000` states during speed changes do not trigger false fan-OFF events or relay chatter.
- Accept only the 6 valid patterns above. If an invalid pattern persists (e.g., two pins stuck LOW), retain the previous safe fan output and log a diagnostic.
- At boot, capture the stable regulator pattern as a baseline without triggering a speed command.

---

## 5. 74HC595 Bit Assignment & Fan Speed-to-Relay Mapping

### Confirmed Hardware Interface
- **Polarity:** **Active-low** optocoupler relay board (`0xFF` = all 8 relays OFF; `0` = relay ON, `1` = relay OFF).
- **Driver Stage:** Direct connection from 74HC595 `Q0–Q7` to optocoupler relay inputs (no intermediate transistors).
- **Confirmed Fan Relay Bits (`Q4–Q7`):**
  - `Q4` (bit 4, mask `0x10`) = **Fan Relay R1**
  - `Q5` (bit 5, mask `0x20`) = **Fan Relay R2**
  - `Q6` (bit 6, mask `0x40`) = **Fan Relay R3**
  - `Q7` (bit 7, mask `0x80`) = **Fan Relay R4**
- **Provisional Lighting Bits (`Q0–Q3` — configurable in `config.h`, confirm before energizing mains):**
  - `Q0` (bit 0, mask `0x01`) = **Tubelight (Light)** *(provisional default)*
  - `Q1` (bit 1, mask `0x02`) = **Smart Lamp (Bulb)** *(provisional default)*
  - `Q2–Q3` (bits 2–3) = Spare / unused (`1` = OFF)

### Fan Speed Relay Table (`Q7 Q6 Q5 Q4` = `R4 R3 R2 R1`)

| Fan Speed | Active Relays | Active-High Logical Mask (`Q7..Q0`) | Active-Low 74HC595 Fan Bits (`Q7..Q4`) |
|---:|---|:---:|:---:|
| 0 (OFF) | None | `0b0000xxxx` | `1111` (all fan relays OFF) |
| 1 | R3 (`Q6`) | `0b0100xxxx` | `1011` (`Q6` LOW) |
| 2 | **R2 (`Q5`)** | `0b0010xxxx` | `1101` (`Q5` LOW) |
| 3 | R2 + R1 (`Q5 + Q4`) | `0b0011xxxx` | `1100` (`Q5, Q4` LOW) |
| 4 | R2 + R3 (`Q5 + Q6`) | `0b0110xxxx` | `1001` (`Q6, Q5` LOW) |
| 5 | R4 (`Q7`) | `0b1000xxxx` | `0111` (`Q7` LOW) |

**Critical rule:** Speed 2 activates **R2 (`Q5`)**, not R3 (`Q6`).

---

## 6. Fan State Machine & Command Priorities

State variables:
```cpp
bool fanPower;
uint8_t fanSpeed;          // 0–5 (0 = OFF)
uint8_t lastNonZeroSpeed;  // 1–5 (default valid speed e.g. 1 or 3 if NVS empty)
```

| Trigger Event | Resulting State & Output |
|---|---|
| RainMaker slider = `0` | `fanPower = false`, `fanSpeed = 0`, all fan relays OFF (`lastNonZeroSpeed` preserved) |
| RainMaker slider = `1–5` | `fanPower = true`, `fanSpeed = N`, `lastNonZeroSpeed = N`, relays set to speed `N` |
| RainMaker fan switch `ON` | `fanPower = true`, `fanSpeed = lastNonZeroSpeed`, slider synced to `lastNonZeroSpeed` |
| RainMaker fan switch `OFF` | `fanPower = false`, `fanSpeed = 0`, slider synced to `0` (`lastNonZeroSpeed` preserved) |
| Manual fan wall switch toggled `ON` | `fanPower = true`, `fanSpeed = lastNonZeroSpeed`, RainMaker synced |
| Manual fan wall switch toggled `OFF` | `fanPower = false`, `fanSpeed = 0`, RainMaker synced |
| New manual regulator move to `1–5` | `fanPower = true`, `fanSpeed = N`, `lastNonZeroSpeed = N`, RainMaker synced |
| New manual regulator move to `0` | `fanPower = false`, `fanSpeed = 0`, RainMaker synced (`lastNonZeroSpeed` preserved) |
| Power restoration | Restore saved `fanPower`, `fanSpeed`, and `lastNonZeroSpeed` from NVS |

### Critical Override & Boot Rules
- **App-OFF vs. Unchanged Regulator:** If RainMaker turns the fan OFF while the physical regulator knob remains at a nonzero position (e.g., Speed 3), the fan stays OFF. Only a **newly detected stable pattern change** counts as a manual regulator command.
- **Boot Baseline Rule:** If NVS saved state and boot regulator position differ, NVS restoration takes precedence; wait for a subsequent physical regulator movement before accepting manual regulator commands.
- **Explicit Command Sources:** Tag every state transition with `SRC_RAINMAKER`, `SRC_WALL_SWITCH`, `SRC_REGULATOR`, `SRC_BOOT_RESTORE`, or `SRC_SAFETY`.

---

## 7. Relay Output, Power-Loss Restoration & Startup Architecture

### Central Relay Manager (`relay_manager`)
- Owns the 8-bit 74HC595 shadow register exclusively (`0xFF` = all relays OFF).
- Forces `0xFF` (all relays OFF) immediately during early boot before latching outputs.
- Executes **break-before-make** relay transitions when changing fan speeds:
  1. Set `Q4–Q7` high (`|= 0xF0`) to turn OFF active fan relays while preserving `Q0–Q3` lighting bits.
  2. Wait configurable relay dead-time (`RELAY_BBM_DEADTIME_MS`, e.g., `20–50 ms`).
  3. Clear only the target speed bits in `Q4–Q7` to energize the new fan relay combination.

### Confirmed Power-Loss Restoration Policy
- **All three Version 1 appliances** (Tubelight, Smart Lamp, and Ceiling Fan) persist their state to NVS and **restore their previous ON/OFF and speed state** upon power restoration.
- Validate all NVS keys on boot; fall back to safe OFF defaults if NVS is uninitialized or out of range.

### Deterministic Startup Sequence (Version 1)
