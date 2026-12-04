#include <Arduino.h>
#include "config.h"
#include "climate.h"
#include "access.h"
#include "intrusion.h"

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("Smart home booting");
  climate_setup();
  access_setup();
  intrusion_setup();
}

void loop() {
  climate_update();
  access_update();
  intrusion_update();
}
