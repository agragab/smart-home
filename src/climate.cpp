#include <Arduino.h>
#include "config.h"
#include "climate.h"

static unsigned long lastRun = 0;

void climate_setup() {
  Serial.println("[E3] climate setup");
}

void climate_update() {
  if (millis() - lastRun < 2000) return;   // run every 2 s, never block
  lastRun = millis();
  Serial.println("[E3] tick");
}
