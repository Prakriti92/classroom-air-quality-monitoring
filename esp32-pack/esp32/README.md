# ESP32 node (real device)

DHT11 temperature/humidity sensor and an LED, connected to the Smart Classroom MQTT broker.

## Wiring

| ESP32 pin | Goes to |
|---|---|
| 3V3 | DHT11 VCC (+) |
| GND | DHT11 GND (-) and the LED cathode (short leg) |
| GPIO 4 | DHT11 DATA (a bare 4-pin sensor needs a 10 kOhm resistor between DATA and VCC; a 3-pin module already has it) |
| GPIO 26 | 220 Ohm resistor, then the LED anode (long leg) |

## Set up

1. Arduino IDE, install the **ESP32 board package** (Boards Manager, "esp32" by Espressif).
2. Library Manager: **PubSubClient**, **DHT sensor library** (Adafruit), **Adafruit Unified Sensor**.
3. Copy `secrets.h.example` to `secrets.h`, then enter the Wi-Fi name and password, and the IP of the computer that runs Docker. `secrets.h` is never committed.
4. Windows firewall (PowerShell as administrator): `New-NetFirewallRule -DisplayName "MQTT 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow`
5. Board "ESP32 Dev Module", upload, open the Serial Monitor at 115200 baud.

## Topics and messages

| Topic | Direction | Payload |
|---|---|---|
| `classroom/temperature` | ESP32 to broker | `{"device_id":"environment01","room_id":"room101","timestamp":"2026-12-15T20:10:31Z","temperature":21.0}` |
| `classroom/humidity` | ESP32 to broker | `{"device_id":"environment01","room_id":"room101","timestamp":"...","humidity":45.0}` |
| `classroom/esp32/led/cmd` | broker to ESP32 | `{"state":"ON","reason":"..."}` or `ON` / `OFF` (Node-RED decides) |
| `classroom/esp32/led/state` | ESP32 to broker | `ON` / `OFF` (retained) |
| `classroom/esp32/status` | ESP32 to broker | `online`; `offline` is the Last Will |

## Tests

```
docker exec -it classroom-mosquitto mosquitto_sub -t "classroom/#" -v
docker exec classroom-mosquitto mosquitto_pub -t classroom/esp32/led/cmd -m ON
docker exec classroom-mosquitto mosquitto_pub -t classroom/esp32/led/cmd -m OFF
```
Unplug the ESP32: `classroom/esp32/status` becomes `offline`.
Run the simulator without its fake temperature/humidity: `python simulator\classroom_simulator.py live --no-env`

## Troubleshooting

| Symptom | Cause |
|---|---|
| `DHT read failed` | wrong DATA pin, no pull-up resistor, loose wire |
| `MQTT failed, rc=-2` | wrong broker IP, firewall, or ESP32 and computer on different networks |
| `rc=-4` or `-3` | broker reachable but connection lost: check Docker is running |
| Upload fails | hold the BOOT button while "Connecting..." appears |
| Values look doubled in Grafana | the simulator still publishes temperature: use `--no-env` |
