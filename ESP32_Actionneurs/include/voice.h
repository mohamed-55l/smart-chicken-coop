#pragma once
// Voice messages: MP3-TF-16P module (DFPlayer Mini compatible) on UART2.
// The microSD card holds the files mp3/0001.mp3 ... mp3/0009.mp3 (see sounds/).
#include <Arduino.h>

// Not the RXD/TXD pins: those are used by the USB port.
const int PIN_VOICE_RX = 21;  // ESP32 receives, from module TX
const int PIN_VOICE_TX = 22;  // ESP32 sends, to module RX through 1 kOhm

const int VOICE_VOLUME = 20;  // 0 to 30, the speaker is only 0.25 W

enum VoiceMessage {
  VOICE_WELCOME = 1,
  VOICE_DOOR_OPENING = 2,
  VOICE_DOOR_CLOSING = 3,
  VOICE_TEMP_HIGH = 4,
  VOICE_TEMP_CRITICAL = 5,
  VOICE_HUMIDITY_HIGH = 6,
  VOICE_WATER_LOW = 7,
  VOICE_ACKNOWLEDGED = 8,
  VOICE_NORMAL = 9,
};

// Frame: 7E FF 06 command feedback paramHigh paramLow checksumHigh checksumLow EF
inline void voiceCommand(uint8_t command, uint16_t param = 0) {
  uint8_t high = param >> 8, low = param & 0xFF;
  uint16_t sum = 0 - (0xFF + 0x06 + command + high + low);
  uint8_t frame[10] = {0x7E, 0xFF, 0x06, command, 0x00, high, low,
                       (uint8_t)(sum >> 8), (uint8_t)(sum & 0xFF), 0xEF};
  Serial2.write(frame, sizeof(frame));
}

inline void setVoiceVolume(int volume) { voiceCommand(0x06, constrain(volume, 0, 30)); }

inline void playVoice(int message) { voiceCommand(0x12, message); }

// The module needs about 2 s after power-on before it accepts commands.
inline void setupVoice() { Serial2.begin(9600, SERIAL_8N1, PIN_VOICE_RX, PIN_VOICE_TX); }
