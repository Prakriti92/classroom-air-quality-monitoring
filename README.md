# Smart Classroom: Intelligent Classroom Monitoring and Energy Saving

Master IoT 1 - IoT Data Streams 2026 - **Path A (low-rate data)**
Group: Prakriti and Artemis Moradi Kakavand

A small IoT system that watches one classroom (room 101): temperature, humidity, motion and ambient light.
It switches the light on or off by itself, warns when the room is too warm, and warns when the air is too dry or too humid.

> **Server:** Docker Compose on a laptop (agreed with the professor instead of a Raspberry Pi, on <date>).

---

## 1. The problem

Classroom lights are often left on in empty rooms, and nobody notices when the room gets too warm or the air becomes unhealthy.
The system:

1. turns the light **on** when the room is occupied and the ambient light is low,
2. turns it **off** after a period without motion,
3. sends a **notification** when the room is too warm while occupied,
4. sends an **alert** when the humidity is outside a healthy range.

## 2. Architecture

```mermaid
flowchart LR
    subgraph Devices
        ESP[ESP32: DHT11 + LED<br/>real hardware]
        SIM[Python simulator<br/>4 motion + 5 light sensors]
    end
    ESP -- MQTT --> MQ[(Mosquitto<br/>broker)]
    SIM -- MQTT --> MQ
    MQ --> NR[Node-RED<br/>rules + API]
    NR -- LED command, MQTT --> MQ
    NR --> DB[(InfluxDB)]
    NR -- notification --> NTFY[ntfy.sh -> phone]
    DB --> GF[Grafana<br/>dashboard + alerts]
    GF -- alert webhook --> NTFY
    NR -- HTTP --> WEB[REST API + web page]
```

Everything except the ESP32 and the simulator runs in Docker Compose: **Mosquitto, Node-RED, InfluxDB, Grafana**.

## 3. Devices

| Kind | Count | Real or simulated | What it does |
|---|---|---|---|
| Temperature and humidity sensor (DHT11) | 1 | **Real**, on the ESP32 (simulated when no ESP32 is connected) | temperature and humidity every 30 s |
| Motion sensor | 4 | Simulated | occupied / empty |
| Ambient light sensor | 5 | Simulated | light level |
| LED (actuator) | 1 | **Real**, on the ESP32 | turned on/off by Node-RED |

That is 4 kinds and 11 devices.

## 4. Data flow

1. Devices publish JSON messages to MQTT topics.
2. Node-RED subscribes to `classroom/#`, writes every message to InfluxDB and evaluates the four rules.
3. When a rule fires, Node-RED publishes a command back to the ESP32 (retained MQTT message) or sends a phone notification through ntfy.
4. Grafana reads InfluxDB for the dashboard and for two alert rules.

### MQTT topics

| Topic | Direction | Description |
|---|---|---|
| `classroom/temperature` | device -> broker | temperature reading |
| `classroom/humidity` | device -> broker | humidity reading |
| `classroom/motion/{id}` | device -> broker | motion sensor 1-4 |
| `classroom/light/{id}` | device -> broker | light sensor 1-5 |
| `classroom/esp32/led/cmd` | Node-RED -> ESP32 | LED command (retained) |
| `classroom/esp32/led/state` | ESP32 -> broker | LED state `ON` / `OFF` (retained) |
| `classroom/esp32/status` | ESP32 -> broker | `online`; Last Will `offline` |

### Message formats

Temperature (humidity has `"humidity"` instead of `"temperature"`):
```json
{"device_id": "environment01", "room_id": "room101", "timestamp": "2026-12-15T20:10:31+01:00", "temperature": 21.1}
```
Motion: `{"device_id": "...", "room_id": "room101", "timestamp": "...", "motion": true}`
Light: `{"device_id": "...", "room_id": "room101", "timestamp": "...", "light_level": 240}`
LED command:
```json
{"state": "ON", "reason": "occupied, avg light 200", "ts": "2026-12-15T15:44:00Z"}
```
The ESP32 also accepts a plain `ON` or `OFF`. The DHT11 gives whole numbers, so the ESP32 sends integers.

## 5. Decision rules (Node-RED)

| # | Rule | Action |
|---|---|---|
| 1 | Room occupied and average light below 300 lux | LED **ON** (command to the ESP32). It goes off again above 350 lux (hysteresis, so it does not flicker). |
| 2 | No motion for 15 minutes (state and time based) | LED **OFF** |
| 3 | Temperature above 28 C while occupied | phone notification "classroom too warm" (at most once every 30 min) |
| 4 | Humidity below 30 % or above 70 % | alert "air too dry" / "air too humid" |

Rule 2 is the **state/time** rule, rules 1 and 2 are the **command back to a device**, rules 3 and 4 are **notifications**.
The inactivity time can be changed with `INACTIVITY_MIN` in `.env` (use 2 for a quick demo).

## 6. Protocols

- **MQTT** (mandatory): all device communication.
- **HTTP**: Node-RED serves a REST API (`/api/status`) and a web page (`/classroom`) on port 1880. <!-- TODO: confirm with the professor that this counts as the second protocol -->
