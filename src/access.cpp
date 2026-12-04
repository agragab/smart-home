#include <Arduino.h>
#include "config.h"
#include "access.h"

static unsigned long lastRun = 0;

void access_setup() {
  Serial.println("[M3] access setup");
}

void access_update() {
  if (millis() - lastRun < 100) return;   // run every 100 ms, never block
  lastRun = millis();
  Serial.println("[M3] tick");
}