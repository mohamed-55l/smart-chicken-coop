#pragma once
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include "config.h"

// 0.96" OLED modules are sold with an SSD1306 or an SH1106 controller.
// Both answer at the same address, but the SH1106 ignores the "send the whole
// image at once" mode of the Adafruit library and shows random dots.
// show() sends the image page by page, which works with both controllers.
class CoopDisplay : public Adafruit_SSD1306 {
 public:
  // 100 kHz I2C: more reliable than 400 kHz with breadboard wires.
  CoopDisplay() : Adafruit_SSD1306(128, 64, &Wire, -1, 100000UL, 100000UL) {}

  bool start() {
    Wire.beginTransmission(OLED_ADDRESS);
    if (Wire.endTransmission() != 0) return false;

    // The low bits of the status byte identify the controller (SH1106: 8).
    if (Wire.requestFrom(OLED_ADDRESS, (uint8_t)1) == 1) status = Wire.read();
    sh1106 = (status & 0x0F) == 0x08;

    if (!begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, true, false)) return false;
    clearDisplay();
    show();
    return true;
  }

  // Returns false if the display did not acknowledge the image.
  bool show() {
#ifdef WOKWI
    display();
    return true;
#else
    const uint8_t column = sh1106 ? 2 : 0;  // SH1106 memory is 132 columns wide
    const uint8_t* image = getBuffer();
    bool ok = command(0x20) && command(0x02);  // page addressing mode

    for (uint8_t page = 0; page < 8; page++) {
      ok &= command(0xB0 | page);
      ok &= command(0x00 | column);
      ok &= command(0x10);
      for (uint8_t x = 0; x < 128; x += 16) {
        Wire.beginTransmission(OLED_ADDRESS);
        Wire.write(0x40);  // image data follows
        Wire.write(image + page * 128 + x, 16);
        ok &= Wire.endTransmission() == 0;
      }
    }
    return ok;
#endif
  }

  const char* controllerName() const { return sh1106 ? "SH1106" : "SSD1306"; }
  uint8_t statusByte() const { return status; }

 private:
  bool sh1106 = false;
  uint8_t status = 0;

  bool command(uint8_t value) {
    Wire.beginTransmission(OLED_ADDRESS);
    Wire.write((uint8_t)0x00);
    Wire.write(value);
    return Wire.endTransmission() == 0;
  }
};
