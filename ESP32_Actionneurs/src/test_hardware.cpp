// Hardware test: no WiFi, no MQTT.
// Type a letter in the serial monitor to test one part.
#include "actuators.h"

void printMenu() {
  Serial.println("\n=== ACTUATOR NODE TEST ===");
  Serial.println("o/c : door open / close");
  Serial.println("f/s : fan on / off");
  Serial.println("r/g/b/y : LED red / green / blue / orange,  x : LED off");
  Serial.println("z   : buzzer, 1 second");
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
      setBuzzer(true);
      delay(1000);
      setBuzzer(false);
      break;
    case '\r':
    case '\n': return;
    default: printMenu(); return;
  }
  Serial.printf("OK: %c\n", c);
}
