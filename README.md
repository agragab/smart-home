# Smart Home with ESP32-S3

## Project summary

This repository contains a team project for an ESP32-S3 smart-home prototype. The project implements:

- **E3 - Temperature and humidity monitor:** DHT22 sensor and 0.96-inch SSD1306 I2C OLED display.
- **M3 - RFID door access:** RC522 RFID reader, SG90 servo actuator, and timestamped access logging.
- **M8 - Intrusion alarm system:** PIR, reed switches, ultrasonic sensor, siren/buzzer, strobe LED, arm/disarm modes, and notification support.

The firmware uses **Arduino C++ with PlatformIO**. A **Blynk dashboard over Wi-Fi** provides status and remote controls. Bonus features and the final M8 notification provider will be selected later.

## Why the selected features

The selected features cover:

- Digital, analog, I2C, and SPI devices.
- NTP-based timestamps for RFID access records.
- Servo actuation and safe alarm outputs.
- Wi-Fi and Blynk dashboard control.
- Concurrent sensor and actuator scheduling.

The team members will work across the project rather than maintain exclusive feature ownership.

## Hardware

### Core controller

- ESP32-S3 DevKitC-1
- 5 V 3 A USB-C or wall supply
- Separate actuator supply where required, with a common ground

### E3: Climate monitor

- DHT22 temperature/humidity sensor
- 0.96-inch SSD1306 OLED display

### M3: RFID door access

- RC522 RFID reader and authorized RFID cards/tags
- SG90 servo
- Optional status LEDs and buzzer

### M8: Intrusion alarm

- PIR motion sensor
- Door reed switch
- Window reed switch
- HC-SR04 ultrasonic sensor
- Siren/buzzer
- Strobe/status LED

The ultrasonic echo pin must use a voltage divider because ESP32 GPIO pins are not 5 V tolerant.

## Current pin allocation

These placeholders are defined in `include/config.h` and must be verified against the physical wiring.

| Function | ESP32-S3 GPIO |
|---|---:|
| DHT22 | 4 |
| I2C SDA | 8 |
| I2C SCL | 9 |
| RFID SS | 10 |
| SPI MOSI | 11 |
| SPI SCK | 12 |
| SPI MISO | 13 |
| Servo | 15 |
| PIR | 16 |
| Door reed switch | 17 |
| Window reed switch | 18 |
| Ultrasonic trigger | 5 |
| Ultrasonic echo | 6 |
| Buzzer/strobe output | 7 |
| Green status LED | 3 |
| Spare | 14 |

RC522 RST is intended to be powered from 3.3 V according to the skeleton. Final wiring must account for ESP32-S3 and module voltage levels.

## Dashboard

The dashboard uses Blynk over Wi-Fi. The ESP32-S3 sends sensor and alarm state to Blynk and receives dashboard commands.

The dashboard will expose:

- E3 temperature and humidity.
- M3 status and timestamped access log.
- M8 arm/disarm controls and alarm status.
- Sensor states needed for testing and demonstration.

MQTT and external notification providers are not committed. Blynk notifications may be used for M8 after local alarm behavior is complete.

### Example virtual pins

| Virtual pin | Example data/control |
|---|---|
| V0 | Temperature |
| V1 | Humidity |
| V2 | Alarm armed |
| V3 | Alarm active |
| V4 | Manual unlock command |
| V5 | Commanded lock state (-1 unavailable, 0 unlocked, 1 locked) |
| V6 | PIR state |
| V7 | Door reed state |
| V8 | Window reed state |
| V9 | Last RFID access event (string with decision, UID, and UTC timestamp or `TIME_UNAVAILABLE`) |
| V10 | Alarm silence/reset |
| V11 | Ultrasonic distance in cm (Double, -1 to 400, -1 means no valid echo) |

The exact pin mapping will be finalized in the Blynk template.

## Background tasks

The ESP32-S3 continues operating independently of Blynk:

- DHT22 readings every 2-5 seconds.
- OLED refresh every 1-2 seconds.
- RFID polling every 100-200 ms.
- Servo open/hold/close state machine.
- PIR and reed-switch polling with debouncing.
- Ultrasonic distance polling.
- M8 armed/alarm state transitions.
- Access-log creation with NTP timestamps.
- Wi-Fi reconnection.
- Blynk telemetry every 2-5 seconds.

Sensor and actuator loops use `millis()` scheduling or FreeRTOS tasks instead of blocking `delay()` calls. Blynk command handlers change local state and return quickly.

## Project decisions

### Confirmed

- Framework: Arduino C++ on PlatformIO.
- Easy feature: E3 with DHT22 and SSD1306 OLED.
- Medium feature 1: M3 RFID door access with an SG90 servo.
- Medium feature 2: M8 intrusion alarm.
- Dashboard: Blynk dashboard over Wi-Fi.
- The whole team works across all features.

### Pending

- M8 notification provider: MQTT, Telegram, Pushover, or local-only notification.
- Bonus direction: hard feature, high-quality model, cross-team integration, or none.
- Wi-Fi credentials and network environment.
- Final authorized RFID card/tag IDs.
- Servo or solenoid unlock timing and physical door mechanism.
- OLED refresh behavior and local minimum/maximum calculations.

## Incremental delivery plan

No feature is considered complete until it is built and verified on hardware.

1. Establish the ESP32-S3 build, serial logging, safe GPIO usage, Wi-Fi connection, NTP, and Blynk connection.
2. Implement E3: DHT22 reading, OLED display, and dashboard values.
3. Implement M3: RC522 card detection, servo unlock, reject indication, NTP timestamps, and access log.
4. Implement M8: sensor polling, arm/disarm logic, alarm outputs, debounce, and anti-false-trigger behavior.
5. Integrate all modules, improve the dashboard, add Wi-Fi/MQTT behavior if selected, and test failure modes.
6. Create the wiring diagram and test plan.
7. Prepare the final report and live demo.

## Repository layout

- `src/main.cpp` - application entry point and module update loop.
- `src/*.cpp` - feature implementation modules.
- `include/*.h` - public feature interfaces and shared pin configuration.
- `platformio.ini` - PlatformIO board and library configuration.
- `docs/` - planned wiring diagrams, reports, test evidence, and interface contracts.
- `test/` - planned hardware and firmware tests.

## Build and upload

Requirements:

- Visual Studio Code with the PlatformIO extension.
- USB data cable.
- ESP32-S3 board support through PlatformIO.

Build and upload through PlatformIO, or use the project commands:

```sh
pio run
pio run --target upload
pio device monitor --baud 115200
```

Add Wi-Fi and local network settings only through an appropriate configuration mechanism, never as committed credentials.

## Safe actuation

- Use a separate supply for servo or solenoid loads when needed.
- Connect grounds between the ESP32-S3 and actuator supply.
- Do not power a servo or solenoid directly from an ESP32 GPIO or the board's 3.3 V rail.
- Add flyback protection for inductive loads such as relays or solenoids.
- Protect 5 V module outputs connected to ESP32 GPIO pins with level shifting or a voltage divider.

## Testing approach

Feature tests will cover normal operation, rejection/wrong-state behavior, timing, disconnection recovery, and reset/reboot behavior.

Minimum E3 checks:

- Valid and invalid DHT22 readings.
- OLED and dashboard values agree.
- Minimum and maximum values remain correct over time.

Minimum M3 checks:

- Authorized card unlocks and logs successfully.
- Unauthorized card is rejected.
- Servo opens and returns to a locked state.
- Access log retains an accurate NTP timestamp.
- Repeated scans do not generate duplicate unlocks.

Minimum M8 checks:

- Arm/disarm transitions.
- PIR, door, window, and ultrasonic triggers.
- Alarm does not retrigger repeatedly for one event.
- Sensor inputs remain stable under normal vibration or lighting.
- Alarm state remains functional if Wi-Fi or dashboard is unavailable.

## Current limitations

The repository is currently a skeleton. The module implementations print ticks and do not yet control real hardware.

## Deliverables

- Working ESP32-S3 prototype.
- Commented firmware.
- README and this project documentation.
- Fritzing or KiCad wiring diagram.
- 5-10 page final report.
- Live demonstration.
- Test evidence and known issues.

## Milestones

| Target | Expected outcome |
|---|---|
| Week 2-3 | ESP32-S3 online, dashboard connected, common platform working |
| Week 4-5 | E3 and M3 working; initial wiring diagram |
| Week 6-7 | M8 working and modules integrated |
| Week 8 | Optional bonus work, full wiring diagram, testing, final report |
| December 17, 2026 | Code, wiring diagram, and final report submitted |
| December 18, 2026 | Live demo and questions |

## Instructor submission deadline

Team and feature selections were due October 24, 2026 at 11:59 pm. The final code repository, wiring diagram, and report are due December 17, 2026.
