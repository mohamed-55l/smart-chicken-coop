#pragma once
#include "config.h"

// Water level in the tank.
// Real board: HC-SR04 above the tank, looking down. A long distance means an
// empty tank, a short distance means a full tank.
// Wokwi: a potentiometer simulates the level.
struct WaterReading {
  bool ok;      // false: no echo received, do not use the values
  float cm;     // distance from the sensor to the water (0 in Wokwi)
  int percent;  // 0 = empty, 100 = full
};

inline void setupWater() {
#ifndef WOKWI
  pinMode(PIN_TRIG, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_ECHO, INPUT);
#endif
}

#ifdef WOKWI
inline WaterReading readWater() {
  return {true, 0, toPercent(readAnalogAverage(PIN_WATER), 0, 4095)};
}
#else
// Distance in millimeters, or 0 if there is no echo.
inline int measureDistanceMm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(3);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long echoUs = pulseIn(PIN_ECHO, HIGH, 25000);  // 25 ms = about 4 m
  return echoUs * 0.343 / 2;  // sound: 0.343 mm per microsecond, go and return
}

// Median of 3 measurements: one wrong echo does not change the result.
inline WaterReading readWater() {
  int a = measureDistanceMm();
  delay(30);
  int b = measureDistanceMm();
  delay(30);
  int c = measureDistanceMm();
  int mm = max(min(a, b), min(max(a, b), c));
  if (mm == 0) return {false, 0, 0};
  return {true, mm / 10.0f, toPercent(mm, WATER_EMPTY_MM, WATER_FULL_MM)};
}
#endif
