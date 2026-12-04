#include <Arduino.h>

int i = 0;

void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.printf("Hello from ESP32-S3, count = %d\n", i++);
  delay(1000);
}