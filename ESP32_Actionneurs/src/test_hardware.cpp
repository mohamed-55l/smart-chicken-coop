// Hardware test: no WiFi, no MQTT.
// Type a letter in the serial monitor to test one part.
#include "actuators.h"

void printMenu() {
  Serial.println("\n=== ACTUATOR NODE TEST ===");
  Serial.println("o/c : door open / close");
  Serial.println("f/s : fan on / off");
  Serial.println("r/g/b/y : LED red / green / blue / orange,  x : LED off");
  Serial.println("z   : buzzer, 5 tones");
}

void setup() {
  Serial.begin(115200);
  setupActuators();
  printMenu();
}

void loop() {
  updateDoor();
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
    case '\r':
    case '\n': return;
    default: printMenu(); return;
  }
  Serial.printf("OK: %c\n", c);
}
