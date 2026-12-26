// Hardware test: no WiFi, no MQTT.
// Connect one part at a time and check its line in the serial monitor.
#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "oled.h"
#include "water.h"

DHT dht(PIN_DHT, DHT_TYPE);
CoopDisplay display;
bool oledOk = false;

bool i2cPresent(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  dht.begin();
  setupWater();
  Wire.begin(PIN_SDA, PIN_SCL);

  Serial.println("\n=== SENSOR NODE TEST ===");
  Serial.println("I2C devices found:");
  for (uint8_t a = 1; a < 127; a++) {
    if (i2cPresent(a)) Serial.printf("  0x%02X\n", a);
  }

  oledOk = display.start();
  if (oledOk) {
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(2);
    display.println("OLED OK");
    bool sent = display.show();
    Serial.printf("OLED controller: %s (status 0x%02X), image %s\n", display.controllerName(),
                  display.statusByte(), sent ? "sent" : "NOT acknowledged");
  }
}

void loop() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  int ldr = readAnalogAverage(PIN_LDR);
  WaterReading water = readWater();

  Serial.println("------------------------------");
  Serial.printf("OLED   : %s\n", oledOk ? "OK" : "not found");
  if (isnan(t) || isnan(h)) Serial.println("DHT    : not found");
  else Serial.printf("DHT    : %.1f C  %.0f %%\n", t, h);
  Serial.printf("LIGHT  : raw %4d -> %d %%\n", ldr, toPercent(ldr, LDR_RAW_DARK, LDR_RAW_BRIGHT));
  if (water.ok) Serial.printf("WATER  : %.1f cm -> %d %%\n", water.cm, water.percent);
  else Serial.println("WATER  : no echo");
  Serial.printf("BUTTON : %s\n", digitalRead(PIN_BUTTON) == LOW ? "PRESSED" : "released");
  delay(2000);
}
