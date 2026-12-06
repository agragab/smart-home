# AI Context

## Purpose

This file preserves project decisions and implementation progress for future AI-assisted work. Update it after every completed implementation milestone and whenever a decision changes.

## Project identity

- Repository: `agragab/smart-home`
- Platform: ESP32-S3 DevKitC-1
- Framework: Arduino C++ with PlatformIO
- Team size and feature format: 4-5 person team; one easy and two medium features
- Team working arrangement: all team members work across all features

## Required features

| Code | Feature | Core hardware | Main deliverable |
|---|---|---|---|
| E3 | Temperature and humidity monitor | DHT22, SSD1306 OLED | Live temperature/humidity plus min/max values |
| M3 | RFID door access | RC522, SG90 servo | Authorized unlock, reject unauthorized cards, timestamped access log |
| M8 | Intrusion alarm | PIR, reed switches, HC-SR04, siren, strobe | Arm/disarm modes and intrusion notification |

## Confirmed decisions

- E3 uses DHT22.
- E3 uses 0.96-inch SSD1306 OLED.
- M3 uses an SG90 servo.
- M3 access time is based on NTP.
- The shared dashboard is Blynk over Wi-Fi.
- The ESP32 remains the authority for all local sensors, actuators, and safety-critical alarm behavior.
- The initial implementation will use PlatformIO and Arduino C++.
- Bonus choices are deferred.
- M8 notification provider is deferred.
- MQTT and an external notification provider are not assumed to be implemented yet.

## Open decisions

1. M8 notification provider:
   - MQTT dashboard
   - Telegram bot
   - Pushover
   - Local-only alarm
2. Wi-Fi credentials and network address.
3. Authorized RFID card/tag IDs.
4. Servo open angle, close angle, unlock delay, and fail-safe behavior.
5. Door and window reed-switch logic, including normally-open or normally-closed polarity.
6. PIR warm-up and timeout settings.
7. Ultrasonic false-trigger threshold and sensor placement.
8. OLED I2C address and pin verification.
9. Physical model house scope.
10. Hard-feature or cross-team bonus scope.
11. Blynk template, virtual-pin mapping, and authentication token storage.
12. Blynk notification widgets and plan limits.

## Current implementation state

The repository is a skeleton:

- `main.cpp` calls setup/update functions for E3, M3, and M8.
- `climate.cpp` is a 2-second tick placeholder.
- `access.cpp` initializes the RC522, polls for cards every 100 ms, and logs each UID and authorization result to Serial. The allowlist starts empty. The SG90 is commanded to lock at startup and after a timed unlock on an authorized scan. The starting angles and hold time are in `include/config.h`. The PlatformIO build and hardware behavior remain to be verified.
- `intrusion.cpp` implements local M8 sensor polling, arm/disarm, a latched alarm, silence/reset, and the shared buzzer/strobe output. Serial commands `a`, `d`, `s`, and `r` exercise these controls. M8 hardware behavior remains to be verified.
- Shared pin values exist in `include/config.h`.
- No real sensor or actuator implementation is present.
- No Wi-Fi or Blynk dashboard implementation is present.
- Wi-Fi connection starts NTP synchronization. M3 keeps the latest 16 scans in RAM, with UTC timestamps when the clock is valid. Blynk V5 publishes commanded lock state (-1 unavailable, 0 unlocked, 1 locked) and V9 publishes the latest scan. The log clears at reboot.
- No alarm notification implementation is present.

## Pin allocation

All initial pins come from `include/config.h`:

| GPIO | Assignment |
|---:|---|
| 3 | Green status LED |
| 4 | DHT22 |
| 5 | Ultrasonic trigger |
| 6 | Ultrasonic echo; voltage divider required |
| 7 | Buzzer/strobe output |
| 8 | I2C SDA |
| 9 | I2C SCL |
| 10 | RFID SS |
| 11 | SPI MOSI |
| 12 | SPI SCK |
| 13 | SPI MISO |
| 15 | SG90 servo |
| 16 | PIR |
| 17 | Door reed |
| 18 | Window reed |
| 14 | Spare |

Before hardware work, verify that physical wiring and GPIO selection match the board documentation and do not conflict with boot strapping behavior.

## Architecture direction

Use Blynk as the interface and notification layer, not as the authority for local safety or control.

Use non-blocking module updates from `main.cpp`. Sensor and actuator loops must continue if Wi-Fi or Blynk is offline.

- `climate_setup()` / `climate_update()`: sensor, OLED, and climate state.
- `access_setup()` / `access_update()`: SPI/RFID, servo, NTP, access log, and web-facing state.
- `intrusion_setup()` / `intrusion_update()`: sensors, arming state, alarm debounce, outputs, and web-facing state.

Keep shared state small and explicitly defined. A project-wide Wi-Fi/Blynk module should maintain the cloud connection and expose a limited command API to the feature modules. Blynk command handlers should only request state changes; they must not block for servo movement, alarms, or network operations.

### Recurring background tasks

| Task | Recurrence | Purpose |
|---|---|---|
| DHT22 sampling | Every 2-5 seconds | Read temperature and humidity |
| OLED refresh | Every 1-2 seconds | Display current climate and status values |
| RFID polling | Every 100-200 ms | Detect cards and validate local authorized UIDs |
| Servo state machine | Timed event-driven updates | Unlock, hold, and return to locked |
| PIR polling | Every 50-100 ms | Detect armed motion |
| Reed-switch polling | Every 50-100 ms | Detect door/window changes with debouncing |
| Ultrasonic polling | Every 200-500 ms | Detect close-proximity intrusion conditions |
| M8 alarm state task | Every 50-100 ms | Arm, disarm, activate, silence, and reset |
| Access-log task | On card presentation | Record UID, authorization result, and NTP timestamp |
| Blynk telemetry | Every 2-5 seconds | Send climate and feature status to Blynk |
| Blynk library loop | Repeated in `loop()` | Maintain the connection and process commands |
| Wi-Fi recovery | Repeated with backoff | Reconnect without blocking feature loops |
| NTP refresh | Periodically or after reconnect | Keep access timestamps accurate |

Use `millis()` scheduling or separate FreeRTOS tasks. Avoid long `delay()` calls in any live loop.

### Example Blynk virtual-pin mapping

| Virtual pin | Example purpose | Direction |
|---|---|---|
| V0 | Temperature | ESP32 to Blynk |
| V1 | Humidity | ESP32 to Blynk |
| V2 | Alarm armed | Bidirectional |
| V3 | Alarm active | ESP32 to Blynk |
| V4 | Manual unlock command | Blynk to ESP32 |
| V5 | Door locked/unlocked status | ESP32 to Blynk |
| V6 | PIR state | ESP32 to Blynk |
| V7 | Door reed state | ESP32 to Blynk |
| V8 | Window reed state | ESP32 to Blynk |
| V9 | Last RFID access event | ESP32 to Blynk |
| V10 | Alarm silence/reset | Blynk to ESP32 |
| V11 | Ultrasonic distance in cm, -1 when no valid echo is available | ESP32 to Blynk |

The virtual-pin mapping is provisional and will be finalized when the Blynk template is created.

### Example Blynk interactions

1. DHT22 reads 24.7 C and 51.2%.
2. The climate task sends those values to V0 and V1.
3. The user presses a Blynk arm button.
4. Blynk sends V2 with value 1.
5. The ESP32 changes the local arm state and reports the result back to V2.
6. PIR detects motion while the local M8 state is armed.
7. M8 activates the buzzer and LED.
8. The ESP32 sends alarm state to V3.
9. The user can silence or reset M8 from V10.

An authorized RFID card does not depend on Blynk:

1. The RFID loop detects a UID.
2. The ESP32 compares it with its local authorization list.
3. The servo state machine opens and closes the door.
4. The access log stores an NTP timestamp.
5. The result is sent to Blynk if online.

Blynk must not bypass the ESP32's authorization and alarm safety rules.

## Incremental implementation sequence

1. Verify clean PlatformIO build and serial output.
2. Add Wi-Fi connection, NTP configuration, and Blynk cloud connection.
3. Implement E3.
4. Implement M3.
5. Implement M8.
6. Integrate dashboard controls and status.
7. Add Blynk notifications and test remote command behavior.
8. Add tests, wiring diagram, report, and optional bonus scope.

## Rules for future AI work

- Do not code unless the current step has been explained and approved.
- Make one implementation step at a time.
- Preserve the existing `climate`, `access`, and `intrusion` module split unless a technical problem requires changing it.
- Use non-blocking updates; avoid `delay()` in live sensor/control loops.
- Verify pin conflicts before adding a dependency or hardware feature.
- Never commit Wi-Fi passwords, Blynk authentication tokens, or secrets.
- Keep credentials outside source-controlled files or in a local ignored secret configuration.
- Use a common ground and separate actuator power where required.
- Protect 5 V-to-3.3 V interfaces.
- Update this file after milestone completion.
- Update `README.md` if behavior or confirmed hardware decisions change.
- Keep generated and local PlatformIO artifacts out of git.

## Validation baseline

Before considering E3 complete:

- DHT22 returns valid readings.
- OLED displays temperature and humidity.
- Blynk displays the current readings.
- Min/max values update correctly.

Before considering M3 complete:

- Authorized UID unlocks the servo.
- Unauthorized UID is rejected.
- Access log contains an NTP timestamp.
- Servo returns to locked position.
- No duplicate unlock occurs from one card presentation.

Before considering M8 complete:

- PIR, door reed, window reed, and ultrasonic sensor states are debounced.
- Arm and disarm states work.
- Alarm activates only from valid armed events.
- Alarm can be silenced/reset from the dashboard or a local control.
- The system remains usable if Wi-Fi is disconnected.

## Known repository state

- `main.cpp`, feature modules, headers, and `platformio.ini` are currently present.
- The headers were moved from `src/` to `include/`; deleted `src/*.h` entries are an existing repository migration state, not a reason to recreate them.
- The project has no committed credentials or Wi-Fi configuration yet.

## Progress log

### 2026-12-04

- Reviewed the project specification PDF.
- Confirmed selected features: E3, M3, and M8.
- Confirmed DHT22, SSD1306 OLED, SG90 servo, and Blynk as the remote dashboard.
- Confirmed Arduino C++ with PlatformIO.
- Deferred M8 notification provider and bonus options.
- Added Blynk as the shared remote dashboard and documented recurring background tasks.
- Recorded a provisional virtual-pin mapping and examples for climate, RFID, and intrusion controls.
- Inspected the existing skeleton.
- Created `README.md` and `AI_CONTEXT.md`.
- No firmware implementation was changed.
