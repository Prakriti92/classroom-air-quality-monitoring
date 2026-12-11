# Smart Classroom - intelligent classroom monitoring and energy saving

**Group:** Artemis MORADI KAKAVAND, Prakriti ADHIKARI - **Path A** (low-rate data, Node-RED)

## Problem
Lights stay on in empty classrooms, and warm or dry/humid air reduces comfort. The system monitors temperature, humidity, occupancy (motion) and ambient light in a classroom, switches a lighting indicator (LED) automatically, and sends a notification when conditions need attention.

## Architecture
```mermaid
flowchart LR
  ESP[ESP32 + DHT22 + LED<br/>real] -- MQTT --> MQ
  SIM[Python simulators<br/>4 motion + 5 light<br/>simulated] -- MQTT --> MQ
  MQ[(Mosquitto<br/>MQTT broker)] --> NR[Node-RED<br/>validate, rules]
  NR -->|write| DB[(InfluxDB 2.7)]
  DB --> GF[Grafana<br/>dashboard + alert]
  NR -->|MQTT command classroom/esp32/led/cmd| MQ
  MQ -->|LED command| ESP
  NR -->|HTTPS push| NTFY[ntfy.sh<br/>phone notification]
  WEB[Web page / REST client] <-->|HTTP: GET /api/status, POST /api/led| NR
```
All four services run in Docker Compose. **What runs where:** the full stack runs on the Raspberry Pi (target). During development it runs on a laptop; simulators can run on either machine (`--broker <pi-ip>`). *Measurements table below to be filled with `docker stats` on the Pi.*

## Data flow
Device -> `classroom/#` (MQTT, QoS 1) -> Node-RED **Validate & route** (type and range checks, bad readings counted and dropped) -> InfluxDB. In parallel the **Decision engine** keeps the room state (last motion, light per sensor, temperature, humidity) and publishes commands and alerts.

## MQTT topics and payloads
| Topic | Direction | Payload | QoS / retain |
|---|---|---|---|
| `classroom/temperature` | device -> system | `{"device_id","room_id","timestamp","temperature"}` | 1 / no |
| `classroom/humidity` | device -> system | `{"device_id","room_id","timestamp","humidity"}` | 1 / no |
| `classroom/motion/{id}` | device -> system | `{"device_id","room_id","timestamp","motion":true}` | 1 / no |
| `classroom/light/{id}` | device -> system | `{"device_id","room_id","timestamp","light_level":123}` | 1 / no |
| `classroom/esp32/led/cmd` | Node-RED -> ESP32 | `{"state":"ON","reason":"...","ts":"..."}` | 1 / **retained** |
| `classroom/esp32/led/state` | ESP32 -> system | `ON` / `OFF` (acknowledgement) | 0 / retained |
| `classroom/esp32/status` | ESP32 -> system | `online` / `offline` (**Last Will**) | 1 / retained |

## Protocols
MQTT (devices, commands) and **HTTP/REST** (web page and API served by Node-RED): `GET /api/status`, `POST /api/led {"mode":"ON|OFF|AUTO"}`, page at `/classroom`. Notifications use HTTPS (ntfy.sh).

## Decisions
1. Occupied (motion in the last 15 min) **and** average light < 300 lux -> LED ON (turns OFF above 350 lux: hysteresis).
2. No motion for 15 min -> LED OFF (state/time based rule).
3. Temperature > 28 degC **while occupied** -> push notification.
4. Humidity < 30 % or > 70 % -> push notification.
Extras: device-offline detection (3 min), 30-minute cool-down per notification, stale sensor values (> 3 min) ignored, manual override from the web page.

## InfluxDB schema
Organization `classroom`, bucket `air_quality`.
| Measurement | Fields | Tags |
|---|---|---|
| `classroom_sensors` | `temperature`, `humidity` (float) | `device_id`, `room_id` |
| `classroom_motion` | `motion` (0/1) | `device_id`, `room_id` |
| `classroom_light` | `light_level` (float) | `device_id`, `room_id` |
| `classroom_events` | `text` (string), `count` | `type` (led / alert / device), `event` |
Tags hold low-cardinality identifiers used to filter and group; fields hold the measured values. *Retention: set a bucket retention period (for example 30 days) in InfluxDB, Buckets, `air_quality`, Edit.*

## Run
```
cp .env.example .env            # Windows: copy .env.example .env, then edit the values
docker compose up -d --build
python -m venv .venv && source .venv/bin/activate && pip install -r requirements.txt   # Windows: .venv\Scripts\Activate.ps1
python simulator/classroom_simulator.py live            # all 10 devices simulated
python simulator/classroom_simulator.py live --no-env   # real ESP32 supplies temperature + humidity
python simulator/classroom_simulator.py demo            # 8-minute scripted scenario for the demo
```
Node-RED http://localhost:1880 - Grafana http://localhost:3000 - InfluxDB http://localhost:8086 - control page http://localhost:1880/classroom.
First start: import `node-red/flows_smart_classroom.json` in Node-RED and set the InfluxDB token in the server node (same value as `INFLUX_TOKEN` in `.env`).
ESP32: open `esp32/esp32_classroom/esp32_classroom.ino`, set WiFi and `MQTT_HOST`, flash.

## Dataset
`dataset/classroom_dataset.csv` (94,021 rows, 3 days, 10 devices, UTC) with labels. Full description: [docs/DATA_DICTIONARY.md](docs/DATA_DICTIONARY.md).

## Measurements (to complete)
| What | How | Result |
|---|---|---|
| CPU / RAM of each container on the Pi | `docker stats --no-stream` | TODO |
| Messages per second | 11 messages / 30 s from the simulators | about 0.4 msg/s (design value) |
| End-to-end delay (publish -> stored in InfluxDB) | compare `timestamp` with the InfluxDB `_time` | TODO |

## Risks
Simulated devices only approximate a real classroom, so they use daily schedules, noise, drift, lost messages and faults. If the ESP32 link fails, the simulator replaces it (`live` without `--no-env`) so the full pipeline keeps running.
