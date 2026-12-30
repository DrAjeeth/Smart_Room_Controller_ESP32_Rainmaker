description: Run Phase 1 architecture, GPIO, state-machine, and RainMaker compatibility review for Version 1 before writing firmware.
---

Review `AGENTS.md` and `SPEC_V1.md` in full, and perform a rigorous **Phase 1 Architecture & Platform Review** for Version 1 (Light, Bulb, and 5-Speed Fan with 5-pin discrete regulator), keeping Version 2 hooks (TM1637 clock and DHT22 sensor) intact.

**Do not generate full firmware source files yet.** Complete these steps:

1. **GPIO Validation:** Audit all Version 1 GPIOs (`25, 26, 27, 34, 35, 36, 39, 32, 33, 13, 14`) and reserved Version 2 GPIOs (`21, 22, 16/17`) against classic ESP32-WROOM-32 capabilities, input-only restrictions, pull-up availability, and boot-strapping behavior.
2. **Active-Low & 5-Pin Break-Before-Make Regulator Logic:** Verify internal consistency of the active-low normalization (`raw LOW -> logical 1`), 5-bit pattern table (`00000`, `10000`–`00001`), and `REGULATOR_SETTLE_MS` settling logic for the physical switch's break-before-make `00000` gap during knob rotation.
3. **Relay Bit Mapping & Polarity Check:** Verify the active-low `0xFF` all-OFF shift-register logic, `Q4–Q7` mapping to `R1–R4`, break-before-make relay switching dead-time, and isolation of `Q0–Q3` lighting bits.
4. **Latching Switch & Fan State Machine:** Provide concise pseudocode for both-edge latching switch handling and the 5-pin regulator decoder, plus a complete state-transition table demonstrating:
   - RainMaker OFF while physical wall switch remains ON, followed by physical switch movement.
   - RainMaker OFF while physical fan regulator stays at a nonzero speed.
5. **RainMaker Framework Comparison:** Check current official Espressif documentation comparing **ESP RainMaker Classic vs. RainMaker Neo** for Arduino IDE on classic ESP32-WROOM-32. Recommend one supported approach, pin exact core/library versions, and cite official Espressif URLs.
6. **Startup & Power-Loss Restoration:** Detail the NVS restoration sequence for Tubelight, Smart Lamp, and Ceiling Fan, ensuring boot regulator position does not override restored fan state.
7. **Initialize `PROJECT_STATUS.md`:** Create `PROJECT_STATUS.md` in the workspace root summarizing confirmed requirements, architecture decisions, pinned framework versions, GPIO/relay tables, the sole remaining question (`Q0–Q3` lighting bit mapping), and next steps.

Stop after presenting the Phase 1 review and creating `PROJECT_STATUS.md`, and wait for user approval before proceeding to Phase 2.