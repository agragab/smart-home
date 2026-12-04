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
}
