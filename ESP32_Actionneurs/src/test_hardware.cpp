// Hardware test: no WiFi, no MQTT.
// Type a letter in the serial monitor to test one part.
#include "actuators.h"
#include "voice.h"

void printMenu() {
  Serial.println("\n=== ACTUATOR NODE TEST ===");
  Serial.println("o/c : door open / close");
  Serial.println("f/s : fan on / off");
  Serial.println("r/g/b/y : LED red / green / blue / orange,  x : LED off");
  Serial.println("z   : buzzer, 5 tones");
  Serial.println("1-9 : voice message,  +/- : volume,  ? : check the MP3 module");
}

int volume = VOICE_VOLUME;

// Print the raw answers of the MP3 module.
void printVoiceAnswers() {
  static int count = 0;
  while (Serial2.available()) {
    uint8_t b = Serial2.read();
    if (b == 0x7E) {
      Serial.print("MP3 module:");
      count = 0;
    }
    if (count < 10) Serial.printf(" %02X", b);
    if (++count == 10) Serial.println();
  }
}

void setup() {
  Serial.begin(115200);
  setupActuators();
  setupVoice();
  printMenu();
}

void loop() {
  updateDoor();
  printVoiceAnswers();
  if (!Serial.available()) return;

  char c = Serial.read();
  switch (c) {
    case 'o': setDoor(true); break;
    case 'c': setDoor(false); break;
    case 'f': setFan(true); break;
    case 's': setFan(false); break;
    case 'r': setLed(255, 0, 0); break;
    case 'g': setLed(0, 255, 0); break;
    case 'b': setLed(0, 0, 255); break;
    case 'y': setLed(255, 80, 0); break;
    case 'x': setLed(0, 0, 0); break;
    case 'z':
      // Several tones: a passive buzzer is much louder near its own frequency.
      for (int hz : {1000, 2000, 2700, 3500, 4000}) {
        Serial.printf("%d Hz\n", hz);
        ledcWriteTone(CH_BUZZER, hz);
        delay(800);
      }
      setBuzzer(false);
      break;
    case '1' ... '9':
      setVoiceVolume(volume);
      delay(200);
      playVoice(c - '0');
      break;
    case '+':
    case '-':
      volume = constrain(volume + (c == '+' ? 2 : -2), 0, 30);
      setVoiceVolume(volume);
      Serial.printf("volume %d/30\n", volume);
      break;
    case '?': voiceCommand(0x48); break;  // number of files on the card
    case '\r':
    case '\n': return;
    default: printMenu(); return;
  }
  Serial.printf("OK: %c\n", c);
}
