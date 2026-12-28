#pragma once
// Decides when each voice message is played.
// The gateway repeats its commands every minute, so a message is only played
// when something changes. Never blocks: call updateVoice() in every loop().
#include "actuators.h"
#include "voice.h"

// Same thresholds as gateway_pc/main.py (alert on / alert off).
const float TEMP_HIGH_ON = 28, TEMP_HIGH_OFF = 26;
const float TEMP_CRITICAL_ON = 32, TEMP_CRITICAL_OFF = 30;
const float HUMIDITY_HIGH_ON = 70, HUMIDITY_HIGH_OFF = 65;
const float WATER_LOW_ON = 20, WATER_LOW_OFF = 25;

const unsigned long VOICE_BOOT_MS = 3000;    // the module is slow to start
const unsigned long VOICE_SETTLE_MS = 1000;  // lets the fan command arrive first
const unsigned long VOICE_GAP_MS = 8000;     // longer than the longest message

bool tempHigh = false, tempCritical = false, humidityHigh = false, waterLow = false;

// ================ QUEUE ================
const int VOICE_QUEUE_SIZE = 6;
int voiceQueue[VOICE_QUEUE_SIZE];
int voiceCount = 0;
unsigned long voiceNextAt = VOICE_BOOT_MS;
bool voiceVolumeSent = false;

inline void say(int message) {
  for (int i = 0; i < voiceCount; i++) {
    if (voiceQueue[i] == message) return;
  }
  if (voiceCount == VOICE_QUEUE_SIZE) return;
  if (voiceCount == 0 && (long)(millis() + VOICE_SETTLE_MS - voiceNextAt) > 0) {
    voiceNextAt = millis() + VOICE_SETTLE_MS;
  }
  voiceQueue[voiceCount++] = message;
}

// A waiting message can become wrong before its turn: do not play it.
inline bool stillTrue(int message) {
  switch (message) {
    // These two also say "the fan is on" (false in MANUAL mode with fan off).
    case VOICE_TEMP_HIGH: return tempHigh && !tempCritical && fanOn;
    case VOICE_HUMIDITY_HIGH: return humidityHigh && fanOn;
    case VOICE_TEMP_CRITICAL: return tempCritical;
    case VOICE_WATER_LOW: return waterLow;
    case VOICE_DOOR_OPENING: return doorTarget == DOOR_OPEN_ANGLE;
    case VOICE_DOOR_CLOSING: return doorTarget == DOOR_CLOSED_ANGLE;
    case VOICE_NORMAL: return !tempHigh && !tempCritical && !humidityHigh && !waterLow;
    default: return true;
  }
}

inline void updateVoice() {
  if (voiceCount == 0 || (long)(millis() - voiceNextAt) < 0) return;

  // The module forgets its volume when it loses power: send it every time.
  if (!voiceVolumeSent) {
    setVoiceVolume(VOICE_VOLUME);
    voiceVolumeSent = true;
    voiceNextAt = millis() + 200;
    return;
  }

  int message = voiceQueue[0];
  voiceCount--;
  for (int i = 0; i < voiceCount; i++) voiceQueue[i] = voiceQueue[i + 1];
  if (!stillTrue(message)) return;

  Serial.printf("Voice message %d\n", message);
  playVoice(message);
  voiceVolumeSent = false;
  voiceNextAt = millis() + VOICE_GAP_MS;
}

// ================ EVENTS ================
inline void updateAlert(bool& active, bool on, bool off, int message) {
  if (!active && on) {
    active = true;
    say(message);
  } else if (active && off) {
    active = false;
    if (stillTrue(VOICE_NORMAL)) say(VOICE_NORMAL);
  }
}

inline void onTemperature(float t) {
  updateAlert(tempCritical, t >= TEMP_CRITICAL_ON, t < TEMP_CRITICAL_OFF, VOICE_TEMP_CRITICAL);
  updateAlert(tempHigh, t >= TEMP_HIGH_ON, t < TEMP_HIGH_OFF, VOICE_TEMP_HIGH);
}

inline void onHumidity(float h) {
  updateAlert(humidityHigh, h >= HUMIDITY_HIGH_ON, h < HUMIDITY_HIGH_OFF, VOICE_HUMIDITY_HIGH);
}

inline void onWater(float w) {
  updateAlert(waterLow, w < WATER_LOW_ON, w >= WATER_LOW_OFF, VOICE_WATER_LOW);
}

// The button only acknowledges an alarm that is active.
inline void onAcknowledged() {
  if (tempCritical || waterLow) say(VOICE_ACKNOWLEDGED);
}

inline void moveDoor(bool open) {
  int before = doorTarget;
  setDoor(open);
  if (doorTarget != before) say(open ? VOICE_DOOR_OPENING : VOICE_DOOR_CLOSING);
}
