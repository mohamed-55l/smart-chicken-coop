#pragma once
// Actuator control, shared by the main program and the hardware test.
#include <Arduino.h>
#include <ESP32Servo.h>

// ================ PINS ================
// Pins 2, 5 and 15 are avoided because they affect how a real ESP32 boots.
const int PIN_SERVO = 18;
const int PIN_BUZZER = 23;  // PASSIVE buzzer
const int PIN_RED = 25;
const int PIN_GREEN = 26;
const int PIN_BLUE = 27;
const int PIN_RELAY = 33;   // fan

// ================ HARDWARE OPTIONS ================
// Most 5V relay modules switch on when the input is LOW.
const bool RELAY_ACTIVE_LOW = true;
// true if the long leg of the RGB LED goes to 3.3V instead of GND.
const bool RGB_COMMON_ANODE = false;

const int DOOR_CLOSED_ANGLE = 0;
const int DOOR_OPEN_ANGLE = 90;
// Slow movement: smaller current peaks and gentler on the door.
const unsigned long DOOR_STEP_MS = 15;

// ================ PWM CHANNELS ================
// The servo uses timer 0, the buzzer timer 2, the LED timer 3.
const int CH_BUZZER = 4;
const int CH_RED = 6;
const int CH_GREEN = 7;
const int CH_BLUE = 14;

Servo doorServo;
int doorAngle = DOOR_CLOSED_ANGLE;
int doorTarget = DOOR_CLOSED_ANGLE;

bool fanOn = false;

inline void setFan(bool on) {
  fanOn = on;
  digitalWrite(PIN_RELAY, on != RELAY_ACTIVE_LOW ? HIGH : LOW);
}

inline void setBuzzer(bool on) { ledcWriteTone(CH_BUZZER, on ? 2000 : 0); }

inline void setLed(uint8_t r, uint8_t g, uint8_t b) {
  if (RGB_COMMON_ANODE) {
    r = 255 - r;
    g = 255 - g;
    b = 255 - b;
  }
  ledcWrite(CH_RED, r);
  ledcWrite(CH_GREEN, g);
  ledcWrite(CH_BLUE, b);
}

inline void setDoor(bool open) { doorTarget = open ? DOOR_OPEN_ANGLE : DOOR_CLOSED_ANGLE; }

// Call this in every loop(): moves the door one degree at a time.
inline void updateDoor() {
  static unsigned long lastStep = 0;
  if (doorAngle == doorTarget || millis() - lastStep < DOOR_STEP_MS) return;
  lastStep = millis();
  doorAngle += doorTarget > doorAngle ? 1 : -1;
  doorServo.write(doorAngle);
}

inline void setupActuators() {
  setFan(false);  // set the level first so the fan does not start at boot
  pinMode(PIN_RELAY, OUTPUT);
  setFan(false);

  ESP32PWM::allocateTimer(0);
  doorServo.setPeriodHertz(50);
  doorServo.attach(PIN_SERVO, 500, 2400);
  doorServo.write(doorAngle);

  ledcSetup(CH_BUZZER, 2000, 8);
  ledcAttachPin(PIN_BUZZER, CH_BUZZER);
  setBuzzer(false);

  ledcSetup(CH_RED, 5000, 8);
  ledcSetup(CH_GREEN, 5000, 8);
  ledcSetup(CH_BLUE, 5000, 8);
  setLed(0, 0, 0);
  ledcAttachPin(PIN_RED, CH_RED);
  ledcAttachPin(PIN_GREEN, CH_GREEN);
  ledcAttachPin(PIN_BLUE, CH_BLUE);
}
