#include <Arduino.h>
#include "config.h"
#include "intrusion.h"

static unsigned long lastRun = 0;

void intrusion_setup() {
  Serial.println("[M8] intrusion setup");
}

void intrusion_update() {
  if (millis() - lastRun < 100) return;   // run every 100 ms, never block
  lastRun = millis();
  Serial.println("[M8] tick");
}
