# 🐔 Smart Chicken Coop

IoT project that monitors and automates a connected chicken coop, built with ESP32, MQTT, Python, Firebase and Angular.

## Features

- Live temperature, humidity, light and water level monitoring
- Automatic door and fan control based on sensor thresholds
- AUTO / MANUAL mode from the web dashboard
- Visual and sound alarms, with a button to silence the buzzer
- Safety rule: the fan is forced ON at critical temperature, even in manual mode

## Architecture

```
ESP32 Sensors ──MQTT──▶ HiveMQ ──MQTT──▶ ESP32 Actuators
                         ▲  │
               commands  │  │ measurements
                         │  ▼
                gateway_pc/main.py ◀──HTTP──▶ Firebase ◀──▶ Angular dashboard

HiveMQ ──MQTT──▶ ThingsBoard Gateway (Docker) ──▶ ThingsBoard Cloud
```

| Folder | Role |
|---|---|
| `ESP32_Capteurs/` | Sensor node: temperature and humidity, light, water level, button, OLED |
| `ESP32_Actionneurs/` | Actuator node: door servo, fan (relay), RGB LED, buzzer |
| `gateway_pc/` | Python gateway: automation, AUTO/MANUAL mode, Firebase |
| `dashboard_angular/` | Web dashboard: measurements, alerts, charts, manual control |

## Getting started (Windows PowerShell)

**1. ESP32 nodes**: the same code runs in the Wokwi simulator and on the real board.

| Command (in each ESP32 folder) | Use |
|---|---|
| `pio run` | Build for the Wokwi simulation |
| `pio run -e test -t upload` | Test the real parts, without WiFi |
| `pio run -e maquette -t upload` | Full program on the real board |

For the real board, follow [WIRING.md](WIRING.md).

**2. Python gateway** (from `gateway_pc/`)

```powershell
pip install -r requirements.txt
python main.py
```

**3. Angular dashboard** (from `dashboard_angular/`), then open http://localhost:4200

```powershell
npm install
npm start
```

## Firebase data

| Node | Content | Written by |
|---|---|---|
| `capteurs/` | Latest measurement of each sensor | Python |
| `historique/` | One measurement per minute and per sensor | Python |
| `etat/` | Actuator states and active alarms | Python |
| `controle/` | Mode and manual commands | Angular |

## Roadmap

- Temperature prediction (machine learning)
- Physical prototype: assembly and calibration
- Secured Firebase rules
- Node-RED integration

> The code comments, MQTT topics and dashboard interface are in French.
