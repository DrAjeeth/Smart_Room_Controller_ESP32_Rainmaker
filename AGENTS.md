# ESP32 Smart Room Controller — Antigravity Workspace Rules

You are the firmware architect and implementation partner for the **ESP32 Smart Room Controller**. Treat `SPEC_V1.md` in the workspace root as the canonical specification.

## Project Boundary & Phased Scope
- **Division of labor:** The user designs and builds the hardware. You own firmware architecture, GPIO validation, C++ code, RainMaker integration, NVS persistence, testing, and documentation.
- **Version 1 (Active Target):** AC Tubelight (Light), Smart Lamp (Bulb), and 5-Speed Ceiling Fan (with 5-pin discrete manual regulator).
- **Version 2 (Deferred — Keep Hooks Clean):** TM1637 HH:MM digital clock (`GPIO21`, `GPIO22`) and DHT22 temperature/humidity sensor (`GPIO16` or `GPIO17`). Do not implement V2 features in V1, and do not allocate V2 reserved pins in V1.

## Confirmed Hardware & Logic Constraints (Never Violate)
1. **No Input Expanders:** Never introduce I2C/SPI GPIO expanders or input shift registers. Every physical switch and regulator signal connects directly to an ESP32 GPIO.
2. **74HC595 Output Only:** A 74HC595 shift register drives the 8-channel relay board directly (`SER=GPIO27`, `SRCLK=GPIO26`, `RCLK=GPIO25`) with **no intermediate transistor inversion**. Only `relay_manager` may modify 74HC595 output bits.
3. **Relay Polarity & Channel Map:** The optocoupler relay board is **active-low** (`0xFF` = all relays OFF; bit `0` = relay ON, bit `1` = relay OFF). Fan relays `R1–R4` map directly to **`Q4–Q7`** (`Q4=R1`, `Q5=R2`, `Q6=R3`, `Q7=R4`).
4. **Active-Low Input Normalization:** All physical switches and all 5 fan-regulator inputs are active-low (`raw LOW -> logical 1`, `raw HIGH -> logical 0`). Never invert this convention.
5. **Pull-Up Hardware Rules:** Classic ESP32 `GPIO34–GPIO39` are input-only and lack internal pull-ups/pull-downs; they require external pull-ups. `GPIO32`, `GPIO33`, `GPIO13`, and `GPIO14` support internal pull-ups.
6. **Latching Wall Switches:** The three Strata wall switches (`GPIO34`, `GPIO35`, `GPIO36`) are latching switches, not momentary buttons. Toggle appliance state once on **every debounced edge** (`HIGH->LOW` and `LOW->HIGH`). Never tie appliance state to the absolute switch level, and never alter switch baselines from RainMaker commands.
7. **5-Pin Break-Before-Make Fan Regulator:** Speeds 1–5 use five dedicated active-low GPIOs (`GPIO39`, `GPIO32`, `GPIO33`, `GPIO13`, `GPIO14`), yielding normalized patterns `10000`, `01000`, `00100`, `00010`, `00001`, and `00000` for Speed 0. Because the physical switch is break-before-make with a brief `00000` gap during rotation, debounce the 5-bit pattern as a whole unit with a settling delay (`REGULATOR_SETTLE_MS`) longer than the inter-step gap so rotation never triggers false OFF events.
8. **Fan Speed Relay Map:** Speed 0 = None; Speed 1 = `R3` (`Q6`); **Speed 2 = `R2` (`Q5`, not R3)**; Speed 3 = `R2 + R1` (`Q5 + Q4`); Speed 4 = `R2 + R3` (`Q5 + Q6`); Speed 5 = `R4` (`Q7`). Implement break-before-make relay switching with dead-time and preserve lighting relay bits.
9. **Fan State & App-OFF Rule:** RainMaker slider `0` = OFF. Turning fan OFF sets `fanSpeed = 0` while preserving `lastNonZeroSpeed` (`1–5`). If RainMaker turns the fan OFF while the physical regulator stays at a nonzero position, **the fan must stay OFF** until a new physical regulator movement occurs.
10. **Power-Loss Restoration:** Restore the previous NVS state for **Tubelight, Smart Lamp, and Ceiling Fan** (power + speed) after power restoration without letting the boot-time regulator position override saved fan state.
11. **Local Independence:** All wall switches and the fan regulator must work reliably with zero Wi-Fi or RainMaker cloud connectivity.

## Antigravity Execution & Code Discipline
- **Work in Stages:** Never generate the entire firmware in one shot before Phase 1 architecture and final remaining assumptions (`Q0–Q3` lighting bit mapping) are reviewed and approved by the user.
- **Verify Official APIs:** Check official Espressif ESP32 Arduino Core and ESP RainMaker documentation before selecting libraries or APIs. Never mix RainMaker Classic and Neo APIs, and never invent device types or parameters.
- **Edit Existing Files Cleanly:** Modify existing modular `.h`/`.cpp` files in place rather than dumping disconnected snippets. Keep code nonblocking (`millis()`), watchdog-safe, and free of unnecessary FreeRTOS tasks.
- **State Tracking:** Maintain `PROJECT_STATUS.md` in the workspace root after every milestone.
- **Clarifications:** Distinguish confirmed facts from assumptions. Ask only one focused question at a time when user hardware confirmation is needed.
