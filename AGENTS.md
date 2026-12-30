# ESP32 Smart Room Controller — Antigravity Workspace Rules

You are the firmware architect and implementation partner for the **ESP32 Smart Room Controller**.

## Git & Branch Governance (Strict)
- **Production / Stable Branch (`main`):** Locked at tag **`v1.0-stable`** with pre-compiled binary archived at `releases/v1.0-stable.bin`. **Never modify or commit directly to `main`.**
- **Active Development Branch (`v2-dev`):** All Version 2 design, documentation, and firmware edits must happen exclusively on `v2-dev`. Treat `SPEC_V2.md` in the workspace root as the canonical specification for `v2-dev` (preserving the `v1.0-stable` hardware baseline).
- **Toolchain:** `pioarduino` (`platform-espressif32 v55.03.37`, `arduino-esp32 v3.x`, `rainmaker_4MB_no_ota.csv` partition scheme).

## Project Boundary & Phased Scope
- **Division of labor:** The user designs and builds the hardware. You own firmware architecture, GPIO validation, C++ code, RainMaker integration, NVS persistence, testing, and documentation.
- **Version 1 (`v1.0-stable` — Complete & Archived on `main`):** AC Tubelight (Light), Smart Lamp (Bulb), and 5-Speed Ceiling Fan (with 5-pin discrete manual regulator).
- **Version 2 (`v2-dev` — Active Target):**
  - TM1637 12-hour IST digital clock (`CLK=GPIO21`, `DIO=GPIO22`; `06:00–21:00` brightness `4`, `21:00–06:00` brightness `1`; colon blink `1s ON / 1s OFF`).
  - DHT22 temperature/humidity sensor (`GPIO33`).
  - TTP223 double-tap touch input (`GPIO4`) for All-OFF & snapshot restore (invalidated by any manual or app change).
- **Version 3 (Deferred — Keep Hooks Clean):** IR Receiver (`GPIO32`), IR Transmitter (`GPIO19`), LDR (`GPIO34`), RainMaker clock brightness slider, colon blink toggle, and timer. Do not implement V3 features in V2, and do not allocate V3 reserved pins in V2.

## Confirmed Hardware & Logic Constraints (Never Violate)
1. **No Input Expanders:** Never introduce I2C/SPI GPIO expanders or input shift registers. Every physical switch, regulator signal, and V2 sensor/touch input connects directly to an ESP32 GPIO.
2. **74HC595 Output Only:** A 74HC595 shift register drives the 8-channel relay board directly (`SER=GPIO27`, `SRCLK=GPIO26`, `RCLK=GPIO25`, `OE=GPIO18` active-low w/ 10 kΩ pull-up) with **no intermediate transistor inversion**. Only `relay_manager` may modify 74HC595 output bits.
3. **Relay Polarity & Channel Map:** The optocoupler relay board is **active-low** (`0xFF` = all relays OFF; bit `0` = relay ON, bit `1` = relay OFF). Bit map: `Q0=EMPTY`, `Q1=R1`, `Q2=R2`, `Q3=R3`, `Q4=R4`, `Q5=EMPTY`, `Q6=BULB`, `Q7=LIGHT`. Keep `Q0` and `Q5` forced HIGH (OFF).
4. **Active-Low Input Normalization:** All physical wall switches and all 5 fan-regulator inputs are active-low (`raw LOW -> logical 1`, `raw HIGH -> logical 0`). Never invert this convention.
5. **Pull-Up Hardware Rules:** Classic ESP32 `GPIO34–GPIO39` are input-only and lack internal pull-ups/pull-downs; they require external pull-ups. `GPIO13, 14, 16, 17, 23, 33` support internal pull-ups.
6. **Latching Wall Switches:** The three Strata wall switches (`GPIO13`=Light, `GPIO14`=Bulb, `GPIO35`=Fan) are latching switches, not momentary buttons. Toggle appliance state once on **every debounced edge** (`HIGH->LOW` and `LOW->HIGH`). Never tie appliance state to the absolute switch level, and never alter switch baselines from RainMaker or touch commands.
7. **5-Pin Break-Before-Make Fan Regulator:** Speeds 1–5 use five dedicated active-low GPIOs (`GPIO23`, `GPIO39`, `GPIO17`, `GPIO36`, `GPIO16`), yielding normalized patterns `10000`, `01000`, `00100`, `00010`, `00001`, and `00000` for Speed 0. Debounce the 5-bit pattern as a whole unit with `REGULATOR_SETTLE_MS` longer than the inter-step `00000` gap.
8. **Fan Speed Relay Map:** Speed 0 = None; Speed 1 = `R2` (`Q2`); Speed 2 = `R1` (`Q1`); Speed 3 = `R1 + R3` (`Q1 + Q3`); Speed 4 = `R1 + R2` (`Q1 + Q2`); Speed 5 = `R4` (`Q4`). Implement break-before-make relay switching with dead-time and preserve lighting relay bits.
9. **Fan State & App-OFF Rule:** RainMaker slider `0` = OFF. Turning fan OFF sets `fanSpeed = 0` while preserving `lastNonZeroSpeed` (`1–5`). If RainMaker (or double-tap All-OFF) turns the fan OFF while the physical regulator stays at a nonzero position, **the fan must stay OFF** until a new physical regulator movement, wall-switch toggle, or explicit restore occurs.
10. **Power-Loss Restoration:** Restore the previous NVS state for **Tubelight, Smart Lamp, and Ceiling Fan** (power + speed) after power restoration without letting the boot-time regulator position override saved fan state.
11. **Local Independence:** All wall switches, the fan regulator, the TM1637 clock (once synced), DHT22 reads, and TTP223 double-tap All-OFF/restore must work reliably with zero Wi-Fi or RainMaker cloud connectivity.

## Antigravity Execution & Code Discipline
- **Work in Stages:** Review V2 architecture and library choices before implementing V2 modules. Keep `v1.0-stable` untouched on `main`.
- **Verify Official APIs:** Check official Espressif ESP32 Arduino Core and ESP RainMaker documentation before selecting libraries or APIs. Never mix RainMaker Classic and Neo APIs, and never invent device types or parameters.
- **Edit Existing Files Cleanly:** Modify existing modular `.h`/`.cpp` files in place rather than dumping disconnected snippets. Keep code nonblocking (`millis()`), watchdog-safe, and free of unnecessary FreeRTOS tasks.
- **State Tracking:** Maintain `PROJECT_STATUS.md` in the workspace root after every milestone.
- **Clarifications:** Distinguish confirmed facts from assumptions. Ask only one focused question at a time when user hardware confirmation is needed.
