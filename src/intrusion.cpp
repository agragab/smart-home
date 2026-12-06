#include <Arduino.h>
#include "config.h"
#include "intrusion.h"

// ===== M8 local intrusion alarm =====
//
// Wiring assumptions (verify on hardware):
// - Reed switches: one leg to the GPIO, the other to GND, internal pull-up.
//   Magnet present (door/window closed) pulls the pin LOW.
// - PIR (HC-SR501 style): 3.3 V-compatible digital output, HIGH = motion.
// - HC-SR04: 5 V supply, ECHO through a voltage divider to the GPIO.

// Tuning
static constexpr unsigned long INPUT_POLL_MS = 20;     // reed + PIR sampling
static constexpr unsigned long DEBOUNCE_MS = 50;       // input must be stable this long
static constexpr unsigned long PIR_WARMUP_MS = 30000;  // ignore PIR after power-on
static constexpr unsigned long US_PERIOD_MS = 250;     // ultrasonic measurement period
static constexpr float US_NEAR_CM = 30.0f;             // closer than this counts as "near"
static constexpr uint8_t US_CONFIRM_COUNT = 3;         // consecutive readings to change state
static constexpr unsigned long US_LOG_MS = 2000;       // periodic distance log for calibration
static constexpr int REED_CLOSED_LEVEL = LOW;
static constexpr int ALARM_ACTIVE_LEVEL = HIGH;
static constexpr unsigned long ALARM_FLASH_MS = 250;
static constexpr unsigned long US_MIN_ECHO_US = 116;   // 2 cm
static constexpr unsigned long US_MAX_ECHO_US = 23200; // 400 cm

// ----- Debounced digital input -----
struct DebouncedInput {
  const char *name;
  uint8_t pin;
  int stableLevel;
  int lastRawLevel;
  unsigned long rawChangedAt;
};

static void debounceInit(DebouncedInput &in, uint8_t mode) {
  pinMode(in.pin, mode);
  in.stableLevel = in.lastRawLevel = digitalRead(in.pin);
  in.rawChangedAt = millis();
}

// Returns true when the debounced level changes.
static bool debounceUpdate(DebouncedInput &in, unsigned long now) {
  const int raw = digitalRead(in.pin);
  if (raw != in.lastRawLevel) {
    in.lastRawLevel = raw;
    in.rawChangedAt = now;
    return false;
  }
  if (raw != in.stableLevel && now - in.rawChangedAt >= DEBOUNCE_MS) {
    in.stableLevel = raw;
    return true;
  }
  return false;
}

static DebouncedInput pir = {"PIR", PIN_PIR};
static DebouncedInput reedDoor = {"Door", PIN_REED_DOOR};
static DebouncedInput reedWindow = {"Window", PIN_REED_WIN};

static bool pirReady = false;
static unsigned long setupAt = 0;

// ----- Ultrasonic (interrupt-timed echo, never blocks) -----
static volatile unsigned long echoStartUs = 0;
static volatile unsigned long echoWidthUs = 0;
static volatile bool echoDone = false;
static volatile bool echoWaiting = false;
static volatile bool echoSawRise = false;
static volatile unsigned long echoTriggeredUs = 0;
static portMUX_TYPE echoMux = portMUX_INITIALIZER_UNLOCKED;

static void IRAM_ATTR onEchoChange() {
  const bool high = digitalRead(PIN_US_ECHO) == HIGH;
  const unsigned long now = micros();
  portENTER_CRITICAL_ISR(&echoMux);
  if (echoWaiting && now - echoTriggeredUs <= US_MAX_ECHO_US) {
    if (high) {
      echoStartUs = now;
      echoSawRise = true;
    } else if (echoSawRise) {
      echoWidthUs = now - echoStartUs;
      echoDone = true;
      echoWaiting = false;
    }
  }
  portEXIT_CRITICAL_ISR(&echoMux);
}

static float distanceCm = -1.0f;  // -1 = no echo / out of range
static bool usNear = false;
static uint8_t usStreak = 0;      // consecutive readings disagreeing with usNear

static void ultrasonicTrigger() {
  portENTER_CRITICAL(&echoMux);
  echoDone = false;
  echoSawRise = false;
  echoTriggeredUs = micros();
  echoWaiting = true;
  portEXIT_CRITICAL(&echoMux);
  digitalWrite(PIN_US_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_US_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_US_TRIG, LOW);
}

// Called once per period: collect the previous measurement, then start the next one.
static void ultrasonicUpdate(unsigned long now) {
  static unsigned long lastLog = 0;

  portENTER_CRITICAL(&echoMux);
  const unsigned long width = echoDone ? echoWidthUs : 0;
  echoWaiting = false;
  portEXIT_CRITICAL(&echoMux);
  const bool valid = width >= US_MIN_ECHO_US && width <= US_MAX_ECHO_US;
  distanceCm = valid ? width / 58.0f : -1.0f;
  const bool readingNear = distanceCm < US_NEAR_CM;

  // Missing or malformed echoes never confirm either a near or a clear state.
  if (!valid) {
    usStreak = 0;
  } else if (readingNear != usNear) {
    if (++usStreak >= US_CONFIRM_COUNT) {
      usNear = readingNear;
      usStreak = 0;
      Serial.printf("[M8] Ultrasonic: %s (%.1f cm)\n", usNear ? "NEAR" : "clear", distanceCm);
    }
  } else {
    usStreak = 0;
  }

  if (now - lastLog >= US_LOG_MS) {
    lastLog = now;
    if (distanceCm < 0) {
      Serial.println("[M8] Distance: no echo");
    } else {
      Serial.printf("[M8] Distance: %.1f cm\n", distanceCm);
    }
  }

  ultrasonicTrigger();
}

static const char *reedText(int level) {
  return level == REED_CLOSED_LEVEL ? "CLOSED" : "OPEN";
}

static IntrusionState state = IntrusionState::Disarmed;
static unsigned long alarmStartedAt = 0;

static void setAlarmOutput(bool active) {
  digitalWrite(PIN_BUZZER, active ? ALARM_ACTIVE_LEVEL : !ALARM_ACTIVE_LEVEL);
}

static const char *activeTrigger() {
  if (intrusion_door_open()) return "door";
  if (intrusion_window_open()) return "window";
  if (intrusion_motion_detected()) return "motion";
  if (usNear) return "proximity";
  return nullptr;
}

IntrusionState intrusion_state() {
  return state;
}

bool intrusion_motion_detected() {
  return pirReady && pir.stableLevel == HIGH;
}

bool intrusion_door_open() {
  return reedDoor.stableLevel != REED_CLOSED_LEVEL;
}

bool intrusion_window_open() {
  return reedWindow.stableLevel != REED_CLOSED_LEVEL;
}

float intrusion_distance_cm() {
  return distanceCm;
}

bool intrusion_arm() {
  if (state != IntrusionState::Disarmed) return state == IntrusionState::Armed;

  if (const char *trigger = activeTrigger()) {
    Serial.printf("[M8] Cannot arm: %s is active\n", trigger);
    return false;
  }
  state = IntrusionState::Armed;
  Serial.println("[M8] Armed");
  return true;
}

void intrusion_disarm() {
  state = IntrusionState::Disarmed;
  setAlarmOutput(false);
  Serial.println("[M8] Disarmed");
}

void intrusion_silence() {
  if (state == IntrusionState::Alarm) {
    state = IntrusionState::Silenced;
    setAlarmOutput(false);
    Serial.println("[M8] Alarm silenced");
  }
}

bool intrusion_reset() {
  if (state != IntrusionState::Alarm && state != IntrusionState::Silenced) {
    return false;
  }
  if (const char *trigger = activeTrigger()) {
    Serial.printf("[M8] Cannot reset: %s is active\n", trigger);
    return false;
  }
  state = IntrusionState::Armed;
  setAlarmOutput(false);
  Serial.println("[M8] Alarm reset; armed");
  return true;
}

static void handleSerialCommand() {
  if (!Serial.available()) return;

  switch (Serial.read()) {
    case 'a': intrusion_arm(); break;
    case 'd': intrusion_disarm(); break;
    case 's': intrusion_silence(); break;
    case 'r': intrusion_reset(); break;
  }
}

static void updateAlarm(unsigned long now) {
  if (state == IntrusionState::Armed) {
    if (const char *trigger = activeTrigger()) {
      state = IntrusionState::Alarm;
      alarmStartedAt = now;
      Serial.printf("[M8] Alarm: %s\n", trigger);
    }
  }
  if (state == IntrusionState::Alarm) {
    // The buzzer and strobe share the GPIO and pulse together.
    setAlarmOutput((now - alarmStartedAt) / ALARM_FLASH_MS % 2 == 0);
  }
}

void intrusion_setup() {
  Serial.println("[M8] intrusion setup");
  setupAt = millis();
  setAlarmOutput(false);
  pinMode(PIN_BUZZER, OUTPUT);
  setAlarmOutput(false);

  debounceInit(pir, INPUT_PULLDOWN);
  debounceInit(reedDoor, INPUT_PULLUP);
  debounceInit(reedWindow, INPUT_PULLUP);

  pinMode(PIN_US_TRIG, OUTPUT);
  digitalWrite(PIN_US_TRIG, LOW);
  pinMode(PIN_US_ECHO, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_US_ECHO), onEchoChange, CHANGE);

  Serial.printf("[M8] Door: %s, Window: %s, PIR warming up for %lu s\n",
                reedText(reedDoor.stableLevel), reedText(reedWindow.stableLevel),
                PIR_WARMUP_MS / 1000);
  Serial.println("[M8] Commands: a arm, d disarm, s silence, r reset");
}

void intrusion_update() {
  static unsigned long lastInputPoll = 0;
  static unsigned long lastUltrasonic = 0;
  const unsigned long now = millis();

  if (now - lastInputPoll >= INPUT_POLL_MS) {
    lastInputPoll = now;

    if (debounceUpdate(reedDoor, now)) {
      Serial.printf("[M8] Door: %s\n", reedText(reedDoor.stableLevel));
    }
    if (debounceUpdate(reedWindow, now)) {
      Serial.printf("[M8] Window: %s\n", reedText(reedWindow.stableLevel));
    }

    const bool pirChanged = debounceUpdate(pir, now);
    if (!pirReady && now - setupAt >= PIR_WARMUP_MS) {
      pirReady = true;
      Serial.printf("[M8] PIR ready (currently %s)\n", pir.stableLevel ? "MOTION" : "idle");
    } else if (pirReady && pirChanged) {
      Serial.printf("[M8] PIR: %s\n", pir.stableLevel ? "MOTION" : "idle");
    }
  }

  if (now - lastUltrasonic >= US_PERIOD_MS) {
    lastUltrasonic = now;
    ultrasonicUpdate(now);
  }

  handleSerialCommand();
  updateAlarm(now);
}
