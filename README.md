# SERRA

Smart Environment Raspberry Remote Automation: a small greenhouse where M5Stack boards measure the air and the soil, and a decision tree on a Raspberry Pi turns the fan and the pump on and off.

![Arduino](https://img.shields.io/badge/Arduino-00878F?logo=arduino&logoColor=white)
![ESP32](https://img.shields.io/badge/ESP32-E7352C?logo=espressif&logoColor=white)
![M5Stack](https://img.shields.io/badge/M5Stack-555555)
![MQTT](https://img.shields.io/badge/MQTT-660066?logo=mqtt&logoColor=white)
![Mosquitto](https://img.shields.io/badge/Mosquitto-3C5280?logo=eclipsemosquitto&logoColor=white)
![Node-RED](https://img.shields.io/badge/Node--RED-8F0000?logo=nodered&logoColor=white)
![Raspberry Pi](https://img.shields.io/badge/Raspberry%20Pi-A22846?logo=raspberrypi&logoColor=white)
![Decision Tree](https://img.shields.io/badge/Decision%20Tree-555555)

**Authors:** Eglantin Jani ([@eglantinjani](https://github.com/eglantinjani)), Yiheng Zhang ([@Clarviel](https://github.com/Clarviel)), Pengju Zhang

**Period:** November 2026

## Context

Project developed for the **Sensor Network Devices** course.

## Demo

![Air, soil and display nodes in the greenhouse](docs/images/setup.jpg)

[serra_demo.mp4](docs/serra_demo.mp4): the whole system running, with the fan sound.

<p>
  <img src="docs/images/soil_moisture.jpg" width="49%" alt="Soil moisture from 0% to 32%">
  <img src="docs/images/fan_speed.jpg" width="49%" alt="Fan speed from 86% to 70%">
</p>

## Features

- Air temperature and humidity from the ENV III HAT, sent every 5 s
- Soil moisture from an analog sensor, averaged over 32 samples
- Mosquitto broker on the Raspberry Pi, publish/subscribe between all boards
- Node-RED flow that merges the readings and runs a decision tree classifier
- Fan and pump commands sent back on `greenhouse/control`
- Fan speed with PWM, higher when the air is hotter
- Last Will on every board, so the others see when one goes offline
- Fan and pump OFF if no command arrives for 60 s

## Hardware

- M5StickC Plus2 with ENV III HAT (air node)
- M5Stack Core with MH soil moisture sensor (soil node)
- M5Stack Core with L9110 fan module (display node)
- Raspberry Pi with Mosquitto and Node-RED

<p>
  <img src="docs/images/air_node.jpg" width="32%" alt="Air node">
  <img src="docs/images/soil_node.jpg" width="32%" alt="Soil node">
  <img src="docs/images/display_node.jpg" width="32%" alt="Display node">
</p>

<p>
  <img src="docs/images/env3_hat.jpg" width="24%" alt="ENV III HAT">
  <img src="docs/images/soil_sensor.jpg" width="40%" alt="Soil moisture sensor">
  <img src="docs/images/fan_module.jpg" width="24%" alt="L9110 fan module">
</p>

## Pinout

| Board | Pin | Function | Component |
|---|---|---|---|
| M5StickC Plus2 | G0 | I2C SDA | ENV III HAT |
| M5StickC Plus2 | G26 | I2C SCL | ENV III HAT |
| M5Stack Core (soil) | G36 | ADC input | Soil sensor AO, powered at 3V3 |
| M5Stack Core (display) | G26 | GPIO output | L9110 INA |
| M5Stack Core (display) | G5 | PWM | L9110 INB, powered at 5V |

## MQTT topics

| Topic | Payload | From | To |
|---|---|---|---|
| `airdata` | `27.7,45` (temp, hum) | Air node | Node-RED, display |
| `soildata` | `42` (100 − moisture) | Soil node | Node-RED, display |
| `greenhouse/control` | `{"pump_state":0,"fan_state":1}` | Node-RED | Display node |
| `serra/<node>/status` | `online` / `offline` (retained) | Every node | Every node |

## Model

The training data comes from the public dataset [Data from a greenhouse with and without 'Stringless Blue Lake' bean crop](https://doi.org/10.5281/zenodo.12175649) on Zenodo (`greenhouse_dataset_cc.csv`). We used a balanced subset of 1000 rows, 250 per class.

- Inputs: temperature, humidity, soil value
- Output: class 0–3, with pump = class % 2 and fan = class / 2
- In the dataset a high soil value means dry soil, so the soil node sends 100 − moisture
- Fan speed by temperature: PWM 140 below 22 °C, 180 below 25 °C, 220 below 27 °C, 255 above

![Training flow](docs/images/nodered_training.png)

![Live flow](docs/images/nodered_live.png)

## Documentation

- [serra_presentation.pptx](docs/serra_presentation.pptx): exam presentation
- [serra_demo.mp4](docs/serra_demo.mp4): demo video

## Installation

Requirements: Arduino IDE with the M5Stack board package, and a Raspberry Pi with Mosquitto and Node-RED.

1. Install the Arduino libraries `M5Unified`, `PubSubClient`, `ArduinoJson` and `M5Unit-ENV`.
2. In every sketch set `ssid`, `password` and `mqtt_server` (the IP of the Raspberry Pi).
3. Flash `m5stick` on the M5StickC Plus2, `m5core` on the soil Core and `m5display` on the display Core.
4. Start Mosquitto on the Raspberry Pi on port 1883.
5. In Node-RED import `node-red/flow.json`, run the training flow once, then deploy the live flow.

## Usage

1. Power the three boards: each one shows WiFi and MQTT as ONLINE.
2. The air and soil nodes publish every 5 s (button A sends a reading at once).
3. The display node shows all values and the fan and pump state.
4. Button B on the display node switches the fan by hand, for testing.

## Versions

| Branch | Content |
|---|---|
| [`main`](../../tree/main) | Final version |
| [`exam`](../../tree/exam) | Version presented at the exam |

## Structure

```
serra-greenhouse/
├── m5stick/m5stick.ino        # air node: ENV III, publishes airdata
├── m5core/m5core.ino          # soil node: soil sensor, publishes soildata
├── m5display/m5display.ino    # display node: screen and fan PWM
├── node-red/flow.json         # training flow and live flow
└── docs/
    ├── images/                # photos and screenshots
    ├── serra_presentation.pptx  # presentation
    └── serra_demo.mp4         # demo video
```

## License

MIT
