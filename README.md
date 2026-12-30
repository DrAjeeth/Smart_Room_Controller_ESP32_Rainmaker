**ESP32 Smart Room Controller (ESP RainMaker)**

An industrial-grade, retrofittable smart room switchboard controller built on the ESP32-WROOM-32 and ESP RainMaker. Designed for reliable day-to-day operation alongside existing physical wall switches and a 5-step rotary ceiling fan regulator, featuring break-before-make switching logic, active-low optocoupled relay isolation, and non-volatile power-loss state recovery.

**Key Features**

• Cloud, App & Voice Control: Native integration with the ESP RainMaker mobile app (iOS/Android), Amazon Alexa, and Google Home.
• Dual Physical + Smart Synchronization: Physical wall switches and a 5-speed rotary fan regulator stay in real-time sync with the cloud app without blocking manual operation during Wi-Fi outages.
• Break-Before-Make Fan Regulation: 5-pin active-low manual fan input handling with a settling delay to eliminate relay chatter and prevent capacitor shorting during rotary knob transitions.
• Active-Low Optocoupled Relay Drive: Driven via a 74HC595 shift register with 0xFF all-OFF fail-safe initialization and separated JD-VCC relay coil power to prevent MCU brownouts.
• Power-Loss State Restoration: Automatically saves appliance states to Non-Volatile Storage (NVS) and restores them immediately upon power recovery.

**Project Roadmap**

Version	Branch / Tag	Status	Features:

_Version 1_
	main (v1.0-stable)	Stable / Production	Tubelight (Light), Smart Lamp (Bulb), 5-Speed Ceiling Fan, NVS State Restore
  
_Version 2_
	v2-dev	In Development	4-Digit TM1637 NTP Digital Clock, DHT22 Room Temperature & Humidity Sensor


**Hardware Architecture**

_Core Components_

• Microcontroller: ESP32-WROOM-32 (38-pin DevKit)
• Output Expander: 74HC595 8-bit Serial-In, Parallel-Out Shift Register
• Switching Stage: 8-Channel Active-Low Optocoupled Relay Module (JD-VCC jumper removed for isolated 5V coil supply)
• Power Supply: Hi-Link 5V isolated AC-DC module (UPS-backed mains input)
• Version 2 Peripherals (Reserved): TM1637 4-digit 7-segment display, DHT22 (AM2302) temperature/humidity sensor

_Pinout & Shift Register Mapping_

1. 74HC595 Shift Register & Relay Mapping

Signal / Output	ESP32 GPIO / Pin	Function
SER (Data)
	GPIO 27	Serial data input to 74HC595
SRCLK (Clock)
	GPIO 26	Shift register clock
RCLK (Latch)
	GPIO 25	Storage register latch clock
OE (Output Enable)
	GPIO 18 (10kΩ pull-up)	Active-low output enable (held HIGH during boot)
MR (Master Reset)
	3.3V (via 10kΩ pull-up)	Active-low reset tied inactive
Q4 – Q7
	Shift Register Outputs	Mapped to Fan Speed Relays R1 – R4 (Active-Low)

1. 74HC595 Shift Register & Relay MappingExport to Sheets

2. Physical Wall Switches & Fan Regulator Inputs

• Configured with hardware RC debouncing (100nF ceramic capacitors) and pull-ups:
	• Wall Switches & Fan Speed Inputs: GPIO 13, GPIO 14, GPIO 16, GPIO 17, GPIO 23 (Speed 1)

**Repository Structure >**

Smart_Room_Controller_ESP32_Rainmaker/
├── .agents/workflows/          # Automated review & development workflows
├── firmware/
│   └── smart_room_controller/  # Main ESP32 source code (.ino / .cpp)
├── releases/
│   └── v1.0-stable.bin         # Pre-compiled production binary (v1.0-stable)
├── AGENTS.md                   # AI coding agent constraints & architecture rules
├── PROJECT_STATUS.md           # Current milestone & branch tracking
├── SPEC_V1.md                  # Locked Version 1 hardware & firmware specification
├── TROUBLESHOOTING.md          # Hardware, power-rail, and serial debugging log
└── platformio.ini              # Build & partition configuration (pioarduino)


**Getting Started -->**

_Prerequisites_

• IDE / Toolchain: VS Code with the pioarduino IDE extension (platform-espressif32 v55.03.37, arduino-esp32 v3.x). (Disable official PlatformIO IDE if installed to avoid toolchain conflicts.)
• Mobile App: ESP RainMaker app on Android or iOS for initial BLE/SoftAP Wi-Fi provisioning.

**Option A**: Flash Pre-Compiled v1.0-stable Binary

You can flash the tested v1.0-stable firmware directly without compiling using esptool:
bash
esptool.py --chip esp32 --port COMx --baud 921600 write_flash 0x10000 releases/v1.0-stable.bin
Use code with caution.
(Replace COMx with your ESP32's serial port, e.g., COM3 on Windows or /dev/ttyUSB0 on Linux.)

**Option B**: Build & Flash from Source

1. Clone the repository:bash
git clone https://github.com/DrAjeeth/Smart_Room_Controller_ESP32_Rainmaker.git
cd Smart_Room_Controller_ESP32_Rainmaker

2. Select your target branch:
	• For stable Version 1: git checkout main
	• For active Version 2 development: git checkout v2-dev


4. Build and upload via CLI:bash
pio run -t upload
pio device monitor


_Provisioning & Factory Reset_

1. Upon first boot, the ESP32 starts in ESP RainMaker Provisioning Mode (BLE).
2. Open the ESP RainMaker app, tap Add Device, and scan the QR code printed in the serial monitor (115200 baud).
3. Select your 2.4 GHz Wi-Fi network to bind the switchboard to your account.
4. All device states are persisted locally in NVS and automatically sync back to the cloud after a power or internet outage.

Safety & Electrical Notes

**WARNING — MAINS VOLTAGE:** This project interfaces with 230V/110V AC mains wiring. Always disconnect main circuit breakers before wiring relays or AC-DC power modules. Ensure proper creepage/clearance isolation between the low-voltage ESP32 logic side and the high-voltage relay contacts, and isolate the relay coil supply (JD-VCC) from the ESP32 3.3V/5V logic rail.

_Documentation & Reference_

• SPEC_V1.md — Complete Version 1 hardware/software specification.
• PROJECT_STATUS.md — Active development status and branch state.
• TROUBLESHOOTING.md — Diagnostics for USB brownouts, boot strapping pins, and RainMaker provisioning.
