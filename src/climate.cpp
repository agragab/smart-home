#include <Arduino.h>
#include "config.h"
#include "climate.h"
#include <DHT.h>

static DHT dht(PIN_DHT, DHT22);

static unsigned long lastRun = 0;
static bool hasReading = false;
static float minTemperature;
static float maxTemperature;
static float minHumidity;
static float maxHumidity;

void climate_setup() {
  Serial.println("[E3] climate setup");
  dht.begin();
}

void climate_update() {
  if (millis() - lastRun < 2000) return;   // run every 2 s, never block
  lastRun = millis();

  const float humidity = dht.readHumidity();
  const float temperature = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("[E3] Failed to read from DHT sensor!");
    return;
  }

  if (!hasReading) {
    minTemperature = temperature;
    maxTemperature = temperature;
    minHumidity = humidity;
    maxHumidity = humidity;
    hasReading = true;
  } else {
    if (temperature < minTemperature) {
      minTemperature = temperature;
    }
    if (temperature > maxTemperature) {
      maxTemperature = temperature;
    }

    if (humidity < minHumidity) {
      minHumidity = humidity;
    }
    if (humidity > maxHumidity) {
      maxHumidity = humidity;
    }
  }

  Serial.printf("[E3] Current: %.1f C, %.1f%% RH\n", temperature, humidity);
  Serial.printf("[E3] Since boot: %.1f to %.1f C, %.1f to %.1f%% RH\n", minTemperature, maxTemperature, minHumidity, maxHumidity);
}
