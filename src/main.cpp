#include <Arduino.h>
#include "config.h"
#include "climate.h"
#include "access.h"
#include "intrusion.h"
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

static void updateBlynk() {
  static int previousStatus = -1;
  const int status = WiFi.status();

  if (status != previousStatus) {
    previousStatus = status;
    Serial.printf("[WiFi] status=%d\n", status);

    if (status == WL_CONNECTED) {
      Serial.print("[WiFi] IP: ");
      Serial.println(WiFi.localIP());
    }
  }

  if (status == WL_CONNECTED) {
    Blynk.run();
  }
}

void publishBlynkValue(int virtualPin, float value) {
  if (WiFi.status() == WL_CONNECTED && Blynk.connected()) {
    Blynk.virtualWrite(virtualPin, value);
  }
}

static bool refreshIntrusionStatus = true;
static bool replyToArmCommand = false;

BLYNK_CONNECTED() {
  refreshIntrusionStatus = true;
}

BLYNK_WRITE(V2) {
  if (param.asInt() == 1) {
    intrusion_arm();
  } else {
    intrusion_disarm();
  }
  replyToArmCommand = true;
}

BLYNK_WRITE(V10) {
  if (param.asInt() == 1) {
    intrusion_disarm();
    replyToArmCommand = true;
  }
}

static void publishIntrusionStatus() {
  if (WiFi.status() != WL_CONNECTED || !Blynk.connected()) {
    return;
  }

  static int lastArmed = -1;
  static int lastAlarm = -1;
  static int lastMotion = -1;
  static int lastDoorOpen = -1;
  static int lastWindowOpen = -1;
  const IntrusionState state = intrusion_state();
  const int armed = state != IntrusionState::Disarmed;
  const int alarm = state == IntrusionState::Alarm || state == IntrusionState::Silenced;
  const int motion = intrusion_motion_detected();
  const int doorOpen = intrusion_door_open();
  const int windowOpen = intrusion_window_open();

  if (refreshIntrusionStatus || replyToArmCommand || armed != lastArmed) {
    Blynk.virtualWrite(V2, armed);
    lastArmed = armed;
  }
  if (refreshIntrusionStatus || alarm != lastAlarm) {
    Blynk.virtualWrite(V3, alarm);
    lastAlarm = alarm;
  }
  if (refreshIntrusionStatus || motion != lastMotion) {
    Blynk.virtualWrite(V6, motion);
    lastMotion = motion;
  }
  if (refreshIntrusionStatus || doorOpen != lastDoorOpen) {
    Blynk.virtualWrite(V7, doorOpen);
    lastDoorOpen = doorOpen;
  }
  if (refreshIntrusionStatus || windowOpen != lastWindowOpen) {
    Blynk.virtualWrite(V8, windowOpen);
    lastWindowOpen = windowOpen;
  }
  refreshIntrusionStatus = false;
  replyToArmCommand = false;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("Smart home booting");
  climate_setup();
  access_setup();
  intrusion_setup();
  WiFi.mode(WIFI_STA);

  WiFi.setAutoReconnect(true);
  WiFi.begin(BLYNK_SSID, BLYNK_PASS);
  Blynk.config(BLYNK_AUTH_TOKEN);
}

void loop() {
  updateBlynk();
  climate_update();
  access_update();
  intrusion_update();
  publishIntrusionStatus();
}
