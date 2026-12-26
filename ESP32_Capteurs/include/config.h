#pragma once
#include <Arduino.h>
#include <DHT.h>

// ================ PINS ================
const int PIN_DHT = 4;
const int PIN_LDR = 34;     // analog input
const int PIN_WATER = 35;   // analog input (potentiometer)
const int PIN_BUTTON = 25;  // button to GND, internal pull-up
const int PIN_SDA = 21;
const int PIN_SCL = 22;

// Wokwi only simulates the DHT22. The real node uses a DHT21 / AM2301
// (use DHT11 for the sensor included in the kit).
#ifdef WOKWI
#define DHT_TYPE DHT22
#else
#define DHT_TYPE DHT21
#endif

const uint8_t OLED_ADDRESS = 0x3C;

// ================ CALIBRATION ================
// Raw values printed by the "test" program.
// If the light percentage goes the wrong way, swap DARK and BRIGHT.
const int LDR_RAW_DARK = 4095;
const int LDR_RAW_BRIGHT = 0;
const int WATER_RAW_EMPTY = 0;
const int WATER_RAW_FULL = 4095;

// Average of several readings: the ESP32 ADC is noisy.
inline int readAnalogAverage(int pin) {
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(pin);
  return sum / 16;
}

inline int toPercent(int raw, int rawZero, int rawHundred) {
  return constrain(map(raw, rawZero, rawHundred, 0, 100), 0, 100);
}
