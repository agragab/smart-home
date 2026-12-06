#pragma once

#include <blynk_config.h>
// ===== Pin map: ESP32-S3 DevKitC-1, open side only =====
// E3 - climate
#define PIN_DHT         4
#define PIN_I2C_SDA     8
#define PIN_I2C_SCL     9
// M3 - RFID access (RC522 RST wired to 3V3)
#define PIN_RFID_SS    10
#define PIN_SPI_MOSI   11
#define PIN_SPI_SCK    12
#define PIN_SPI_MISO   13
#define PIN_SERVO      15
// Starting angles for bench testing. Calibrate with the finished latch.
constexpr int SERVO_LOCKED_ANGLE = 30;
constexpr int SERVO_UNLOCKED_ANGLE = 90;
constexpr unsigned long SERVO_UNLOCK_HOLD_MS = 3000;
// M8 - intrusion alarm
#define PIN_PIR        16
#define PIN_REED_DOOR  17
#define PIN_REED_WIN   18
#define PIN_US_TRIG     5
#define PIN_US_ECHO     6   // through voltage divider!
// Shared
#define PIN_BUZZER      7   // red LED wired in parallel
#define PIN_LED_GREEN   3
#define PIN_SPARE      14
