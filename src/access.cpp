#include <Arduino.h>
#include <MFRC522.h>
#include <SPI.h>
#include <array>
#include <cstring>
#include <esp_arduino_version.h>
#include <time.h>

#include "access.h"
#include "config.h"
#include "intrusion.h"

namespace {

constexpr unsigned long POLL_INTERVAL_MS = 100;
constexpr byte RFID_RESET_UNUSED = 0xFF;  // RC522 RST is wired to 3.3 V.
// One short beep on a denied card. The red LED shares the buzzer GPIO.
constexpr unsigned long DENIED_BEEP_MS = 200;
constexpr unsigned long SERVO_PWM_HZ = 50;
constexpr unsigned int SERVO_PWM_BITS = 14;
constexpr unsigned long SERVO_PERIOD_US = 1000000 / SERVO_PWM_HZ;
// SG90-style servos sweep their full ~180° over 500-2500 us.
constexpr unsigned long SERVO_MIN_PULSE_US = 500;
constexpr unsigned long SERVO_MAX_PULSE_US = 2500;
#if ESP_ARDUINO_VERSION_MAJOR < 3
constexpr byte SERVO_PWM_CHANNEL = 0;
#endif

struct AuthorizedCard {
  byte length;
  byte uid[10];
};

constexpr std::array<AuthorizedCard, 2> AUTHORIZED_CARDS{{
    {4, {0x89, 0xE3, 0xB7, 0x6E}},
    {4, {0xEB, 0x2F, 0x2D, 0xBC}},
}};

MFRC522 reader(PIN_RFID_SS, RFID_RESET_UNUSED);
unsigned long lastPollMs = 0;
unsigned long unlockStartedMs = 0;
bool servoReady = false;
bool unlocked = false;
unsigned long deniedBeepStartedMs = 0;
bool deniedBeepActive = false;
constexpr size_t ACCESS_LOG_CAPACITY = 16;
constexpr time_t EARLIEST_VALID_TIME = 1704067200;  // 2024-01-01 UTC
std::array<std::array<char, 80>, ACCESS_LOG_CAPACITY> accessLog{};
size_t nextLogEntry = 0;
size_t logSize = 0;
uint32_t eventSequence = 0;

bool setupServoPwm() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  return ledcAttach(PIN_SERVO, SERVO_PWM_HZ, SERVO_PWM_BITS);
#else
  if (ledcSetup(SERVO_PWM_CHANNEL, SERVO_PWM_HZ, SERVO_PWM_BITS) == 0) {
    return false;
  }
  ledcAttachPin(PIN_SERVO, SERVO_PWM_CHANNEL);
  return true;
#endif
}

void moveServo(int angle) {
  const unsigned long pulseUs = map(constrain(angle, 0, 180), 0, 180, SERVO_MIN_PULSE_US, SERVO_MAX_PULSE_US);
  const unsigned long duty = pulseUs * (1UL << SERVO_PWM_BITS) / SERVO_PERIOD_US;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PIN_SERVO, duty);
#else
  ledcWrite(SERVO_PWM_CHANNEL, duty);
#endif
}

// The intrusion alarm owns the buzzer while it is sounding.
bool alarmOwnsBuzzer() {
  return intrusion_state() == IntrusionState::Alarm;
}

void startDeniedBeep() {
  if (alarmOwnsBuzzer()) {
    return;
  }
  digitalWrite(PIN_BUZZER, HIGH);
  deniedBeepStartedMs = millis();
  deniedBeepActive = true;
}

bool isAuthorized(const MFRC522::Uid& uid) {
  for (const auto& card : AUTHORIZED_CARDS) {
    if (uid.size == card.length &&
        std::memcmp(uid.uidByte, card.uid, card.length) == 0) {
      return true;
    }
  }

  return false;
}

void logDecision(const MFRC522::Uid& uid, bool authorized) {
  char uidText[sizeof(uid.uidByte) * 3] = {};
  for (byte i = 0; i < uid.size; ++i) {
    snprintf(uidText + i * 3, 3, "%02X", static_cast<unsigned int>(uid.uidByte[i]));
    if (i + 1 < uid.size) {
      uidText[i * 3 + 2] = ':';
    }
  }

  char timestamp[21] = "TIME_UNAVAILABLE";
  const time_t now = time(nullptr);
  struct tm utc;
  if (now >= EARLIEST_VALID_TIME && gmtime_r(&now, &utc)) {
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc);
  }

  auto& entry = accessLog[nextLogEntry];
  snprintf(entry.data(), entry.size(), "%s UID=%s %s",
           authorized ? "GRANTED" : "DENIED", uidText, timestamp);
  Serial.printf("[M3] %s\n", entry.data());

  nextLogEntry = (nextLogEntry + 1) % accessLog.size();
  if (logSize < accessLog.size()) {
    ++logSize;
  }
  ++eventSequence;
}

}  // namespace

AccessLockState access_lock_state() {
  if (!servoReady) {
    return AccessLockState::Unavailable;
  }
  return unlocked ? AccessLockState::Unlocked : AccessLockState::Locked;
}

uint32_t access_event_sequence() {
  return eventSequence;
}

const char* access_event(size_t age) {
  if (age >= logSize) {
    return nullptr;
  }
  const size_t index = (nextLogEntry + accessLog.size() - 1 - age) % accessLog.size();
  return accessLog[index].data();
}

void access_setup() {
  pinMode(PIN_LED_GREEN, OUTPUT);
  digitalWrite(PIN_LED_GREEN, LOW);

  servoReady = setupServoPwm();
  if (servoReady) {
    moveServo(SERVO_LOCKED_ANGLE);
    Serial.println("[M3] Lock commanded");
  } else {
    Serial.println("[M3] Servo PWM initialization failed");
  }

  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_RFID_SS);
  reader.PCD_Init();

  const byte version = reader.PCD_ReadRegister(MFRC522::VersionReg);
  Serial.printf("[M3] RC522 version register: 0x%02X\n",
                static_cast<unsigned int>(version));

  if (version == 0x00 || version == 0xFF) {
    Serial.println("[M3] Check RC522 power and SPI wiring");
  }
}

void access_update() {
  const unsigned long now = millis();
  if (unlocked && now - unlockStartedMs >= SERVO_UNLOCK_HOLD_MS) {
    moveServo(SERVO_LOCKED_ANGLE);
    digitalWrite(PIN_LED_GREEN, LOW);
    unlocked = false;
    Serial.println("[M3] Lock commanded");
  }

  if (deniedBeepActive && now - deniedBeepStartedMs >= DENIED_BEEP_MS) {
    deniedBeepActive = false;
    if (!alarmOwnsBuzzer()) {
      digitalWrite(PIN_BUZZER, LOW);
    }
  }

  if (now - lastPollMs < POLL_INTERVAL_MS) {
    return;
  }
  lastPollMs = now;

  if (!reader.PICC_IsNewCardPresent() || !reader.PICC_ReadCardSerial()) {
    return;
  }

  const bool authorized = isAuthorized(reader.uid);
  reader.PICC_HaltA();
  if (authorized && servoReady) {
    moveServo(SERVO_UNLOCKED_ANGLE);
    digitalWrite(PIN_LED_GREEN, HIGH);
    unlockStartedMs = millis();
    unlocked = true;
    Serial.println("[M3] Unlock commanded");
  } else if (!authorized) {
    startDeniedBeep();
  }
  logDecision(reader.uid, authorized);
}
