// Hardware test: no WiFi, no MQTT.
// Connect one part at a time and check its line in the serial monitor.
#include <Arduino.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include "config.h"

DHT dht(PIN_DHT, DHT_TYPE);
Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledOk = false;

bool i2cPresent(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  dht.begin();
  Wire.begin(PIN_SDA, PIN_SCL);

  Serial.println("\n=== SENSOR NODE TEST ===");
  Serial.println("I2C devices found:");
  for (uint8_t a = 1; a < 127; a++) {
    if (i2cPresent(a)) Serial.printf("  0x%02X\n", a);
  }

  oledOk = i2cPresent(OLED_ADDRESS) && display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (oledOk) {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(2);
    display.println("OLED OK");
    display.display();
  }
}

void loop() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  int ldr = readAnalogAverage(PIN_LDR);
  int water = readAnalogAverage(PIN_WATER);

  Serial.println("------------------------------");
  Serial.printf("OLED   : %s\n", oledOk ? "OK" : "not found");
  if (isnan(t) || isnan(h)) Serial.println("DHT    : not found");
  else Serial.printf("DHT    : %.1f C  %.0f %%\n", t, h);
  Serial.printf("LIGHT  : raw %4d -> %d %%\n", ldr, toPercent(ldr, LDR_RAW_DARK, LDR_RAW_BRIGHT));
  Serial.printf("WATER  : raw %4d -> %d %%\n", water, toPercent(water, WATER_RAW_EMPTY, WATER_RAW_FULL));
  Serial.printf("BUTTON : %s\n", digitalRead(PIN_BUTTON) == LOW ? "PRESSED" : "released");
  delay(2000);
}
