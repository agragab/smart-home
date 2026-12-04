#include <Arduino.h>
#include "config.h"
#include "climate.h"
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>

static DHT dht(PIN_DHT, DHT22);
static constexpr uint8_t oledAddress = 0x3C;
static Adafruit_SSD1306 oled(128, 64, &Wire, -1);
static bool oledReady = false;

static unsigned long lastRun = 0;
static bool hasReading = false;
static float minTemperature;
static float maxTemperature;
static float minHumidity;
static float maxHumidity;

void publishBlynkValue(int virtualPin, float value);

static void publishClimate(float temperature, float humidity) {
  publishBlynkValue(0, temperature);
  publishBlynkValue(1, humidity);
}

static void drawClimate(float temperature, float humidity) {
  if (!oledReady) {
    return;
  }

  oled.clearDisplay();
  oled.setCursor(0, 0);

  oled.print("Temp: ");
  oled.print(temperature, 1);
  oled.println(" C");

  oled.print("RH: ");
  oled.print(humidity, 1);
  oled.println(" %");

  oled.println("Since boot");
  oled.print("T: ");
  oled.print(minTemperature, 1);
  oled.print(" to ");
  oled.print(maxTemperature, 1);
  oled.println(" C");

  oled.print("H: ");
  oled.print(minHumidity, 1);
  oled.print(" to ");
  oled.print(maxHumidity, 1);
  oled.println(" %");

  oled.display();
}

void climate_setup() {
  Serial.println("[E3] climate setup");
  dht.begin();
  oledReady = Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL) && oled.begin(SSD1306_SWITCHCAPVCC, oledAddress, false, false);

  if (oledReady) {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 0);
    oled.println("Waiting for sensor");
    oled.display();
  } else {
    Serial.println("[E3] OLED initialization failed");
  }
}

void climate_update() {
  if (millis() - lastRun < 2000) return;   // run every 2 s, never block
  lastRun = millis();

  const float humidity = dht.readHumidity();
  const float temperature = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("[E3] Failed to read from DHT sensor!");
    if (oledReady) {
      oled.clearDisplay();
      oled.setCursor(0, 0);
      oled.println("Sensor error");
      oled.println("Retrying...");
      oled.display();
    }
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

  drawClimate(temperature, humidity);
  publishClimate(temperature, humidity);
  Serial.printf("[E3] Current: %.1f C, %.1f%% RH\n", temperature, humidity);
  Serial.printf("[E3] Since boot: %.1f to %.1f C, %.1f to %.1f%% RH\n", minTemperature, maxTemperature, minHumidity, maxHumidity);
}