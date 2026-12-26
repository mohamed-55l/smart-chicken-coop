#pragma once
#include <Arduino.h>
#include <DHT.h>

// ================ PINS ================
const int PIN_DHT = 4;
const int PIN_LDR = 34;     // analog input
const int PIN_WATER = 35;   // Wokwi only: potentiometer
const int PIN_TRIG = 26;    // HC-SR04 trigger
const int PIN_ECHO = 27;    // HC-SR04 echo, 5V: ALWAYS through the resistors (see WIRING.md)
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
// Values printed by the "test" program.
// If the light percentage goes the wrong way, swap DARK and BRIGHT.
const int LDR_RAW_DARK = 4095;
const int LDR_RAW_BRIGHT = 0;
// Distance from the HC-SR04 to the bottom of the empty tank, and to the water
// when the tank is full. Keep at least 30 mm: the sensor cannot see closer.
const int WATER_EMPTY_MM = 200;
const int WATER_FULL_MM = 50;

// Average of several readings: the ESP32 ADC is noisy.
inline int readAnalogAverage(int pin) {
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(pin);
  return sum / 16;
}

inline int toPercent(int raw, int rawZero, int rawHundred) {
  return constrain(map(raw, rawZero, rawHundred, 0, 100), 0, 100);
}
