# Wiring guide (real board)

## Safety rules

1. **Unplug the USB cable and the 5V adapter before touching any wire.**
2. Wire and test **one part at a time**.
3. ESP32 pins accept **3.3V maximum**. Sensors and the OLED go on `3V3`, never on 5V.
4. The servo and the fan are powered by the **5V adapter**, never by an ESP32 pin.
5. Connect the adapter **GND** to the ESP32 **GND**, but do **not** connect the adapter 5V to the ESP32.
6. If a part gets hot or smells, unplug everything.

```
PC USB ──────▶ ESP32 ──3V3──▶ sensors, OLED
5V adapter ──▶ servo, relay module, fan (through the relay)
adapter GND ── ESP32 GND
```

## Sensor node (`ESP32_Capteurs`)

| Part | Part pin | Connect to |
|---|---|---|
| DHT21 / AM2301 | + (red) | 3V3 |
| | − (black) | GND |
| | Data (yellow) | GPIO 4 |
| Light sensor module | VCC | 3V3 |
| | GND | GND |
| | **AO** (not DO) | GPIO 34 |
| Potentiometer (water level) | Outer pins | 3V3 and GND |
| | Middle pin | GPIO 35 |
| Push button | One side | GPIO 25 |
| | Opposite side | GND |
| OLED 0.96" | VCC / GND | 3V3 / GND |
| | SDA / SCL | GPIO 21 / GPIO 22 |

If the DHT21 is a bare sensor without a module board, add a 10 kΩ resistor between Data and 3V3.
Always trust the labels printed on the part over the wire colors.

## Actuator node (`ESP32_Actionneurs`)

| Part | Part pin | Connect to |
|---|---|---|
| Servo SG90 | Brown | Common GND |
| | Red | Adapter 5V |
| | Orange | GPIO 18 |
| RGB LED | Red leg, through 220 Ω | GPIO 25 |
| | Green leg, through 220 Ω | GPIO 26 |
| | Blue leg, through 220 Ω | GPIO 27 |
| | Longest leg | GND (common cathode) |
| **Passive** buzzer | +, through 220 Ω | GPIO 23 |
| | − | GND |
| Relay module | VCC / GND | Adapter 5V / common GND |
| | IN1 | GPIO 33 |
| Fan 5V | Red | Relay NO1 |
| | Black | Common GND |
| | Relay COM1 | Adapter 5V |

- If the LED only works with its longest leg on 3V3, set `RGB_COMMON_ANODE` to `true` in `actuators.h`.
- If the fan runs when it should be off, set `RELAY_ACTIVE_LOW` to `false` in `actuators.h`.
- If the 1 kΩ resistors are all you have left, they also work for the LED (dimmer light).

## Test each part (no WiFi needed)

In the folder of the node:

```powershell
pio run -e test -t upload
pio device monitor
```

- **Sensor node**: prints every sensor value every 2 seconds.
- **Actuator node**: type a letter to move the door, start the fan, change the LED or sound the buzzer.

## Run the full program

1. Put your WiFi name and password in `include/secrets.h` (copy `secrets.example.h` if it is missing). Git ignores this file. The ESP32 only supports **2.4 GHz** WiFi.
2. In the folder of each node:

```powershell
pio run -e maquette -t upload
pio device monitor
```

Do not run the Wokwi simulation at the same time: both would publish on the same MQTT topics.
