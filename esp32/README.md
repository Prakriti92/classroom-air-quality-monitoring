# ESP32 Classroom Device

This folder contains the ESP32 firmware for the Smart Classroom monitoring system.

## Hardware

- ESP32 DevKit
- DHT11 temperature and humidity sensor
- Built-in ESP32 LED

## Wiring

| Component    | ESP32 connection |
| ------------ | ---------------- |
| DHT11 VCC    | 3.3V             |
| DHT11 GND    | GND              |
| DHT11 DATA   | GPIO 21          |
| Built-in LED | GPIO 2           |

**Note:** If using a bare DHT11 sensor (not a module), connect a 10kΩ pull-up resistor between DATA and 3.3V. DHT11 modules usually include this resistor.

## Required Arduino Libraries

Install these libraries using Arduino IDE Library Manager:

- DHT sensor library by Adafruit
- Adafruit Unified Sensor
- PubSubClient
- ArduinoJson

## Project Structure

```text
esp32/
├── README.md
└── esp32_classroom/
    ├── esp32_classroom.ino
    ├── secrets.h
    └── secrets.h.example
```

**Important:** Do not commit `secrets.h`. It contains private Wi-Fi credentials and must remain ignored by Git. Commit only `secrets.h.example`.

## Configuration

1. Copy `secrets.h.example` to `secrets.h`.
2. Edit `secrets.h` with your Wi-Fi and MQTT broker settings:

```cpp
#define WIFI_SSID "YOUR_WIFI_NAME"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define MQTT_HOST "YOUR_LAPTOP_IP"
#define MQTT_PORT 1883
```

Use the laptop's current Wi-Fi IPv4 address as `MQTT_HOST`. The ESP32 and laptop must be connected to the same Wi-Fi network.

Make sure the MQTT broker is running and TCP port 1883 is accessible through the laptop firewall.

## Uploading the Firmware

1. Open Arduino IDE.
2. Open `esp32_classroom/esp32_classroom.ino`.
3. Select **ESP32 Dev Module** under Tools → Board.
4. Select the correct ESP32 COM port.
5. Check the Wi-Fi and MQTT settings in `secrets.h`.
6. Upload the sketch.
7. Open Serial Monitor at 115200 baud.

The ESP32 should connect to Wi-Fi and MQTT and start publishing sensor readings every 30 seconds.

## MQTT Topics

| Topic                       | Direction      | Description               |
| --------------------------- | -------------- | ------------------------- |
| `classroom/temperature`     | ESP32 → Broker | Temperature readings      |
| `classroom/humidity`        | ESP32 → Broker | Humidity readings         |
| `classroom/esp32/led/cmd`   | Broker → ESP32 | LED control commands      |
| `classroom/esp32/led/state` | ESP32 → Broker | LED state acknowledgement |
| `classroom/esp32/status`    | ESP32 → Broker | Online/offline status     |

The ESP32 accepts LED commands as plain `ON` / `OFF` messages or JSON commands containing a `state` field.

The device publishes `online` after connecting. MQTT Last Will publishes `offline` if the connection is unexpectedly lost.

## Troubleshooting

- If Wi-Fi connection fails, check the SSID and password.
- If MQTT connection fails, verify the broker IP and port.
- If the laptop IP changes, update `MQTT_HOST` in `secrets.h`.
- If DHT readings fail, check the sensor wiring and GPIO 21 connection.
- If the built-in LED does not respond, check the LED command topic and Serial Monitor output.
