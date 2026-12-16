# Smart Classroom: Intelligent Classroom Monitoring and Energy Saving

Master IoT 1 - IoT Data Streams 2026 - **Path A (low-rate data)**
Group: Prakriti and Artemis Moradi Kakavand

**Presentation:** [docs/presentation.pdf](docs/presentation.pdf)

A small IoT system that watches one classroom (room 101): temperature, humidity, motion and ambient light.
It switches the light on or off by itself, warns when the room is too warm, and warns when the air is too dry or too humid.

> **Server:** Docker Compose on a laptop (agreed with the professor instead of a Raspberry Pi).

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
| Temperature and humidity sensor (DHT11) | 1 | **Real**, on the ESP32 (simulated when no ESP32 is connected) | temperature and humidity every 10 s over the USB bridge (30 s with the Wi-Fi firmware or the simulator) |
| Motion sensor | 4 | Simulated | occupied / empty |
| Ambient light sensor | 5 | Simulated | light level |
| LED (actuator) | 1 | **Real**, on the ESP32 | turned on/off by Node-RED |

That is 3 kinds of devices and 10 devices in total: 1 real ESP32 node (DHT11 temperature and humidity sensor plus an LED actuator), 4 simulated motion sensors and 5 simulated light sensors.
## 4. Data flow
1. Devices publish JSON messages to MQTT topics.
2. Node-RED subscribes to `classroom/#`, writes every message to InfluxDB and evaluates the four rules.
3. When a rule fires, Node-RED publishes a command back to the ESP32 (retained MQTT message) or sends a phone notification through ntfy.
4. Grafana reads InfluxDB for the dashboard and for two alert rules.
**How the ESP32 reaches MQTT.** The firmware that connects directly to the broker over Wi-Fi is `esp32/esp32_classroom/esp32_classroom.ino` (MQTT with Last Will and retained LED state). During testing, the phone hotspot refused the board's Wi-Fi connection, so the version we ran is a USB serial bridge. The sketch `esp32/esp32_usb_bridge/esp32_usb_bridge.ino` reads the DHT11 every 10 s and sends `{"t":..,"h":..}` over USB serial. It also switches the LED on the commands `ON` and `OFF`. The script `esp32/usb_gateway.py` runs on the laptop, reads that serial line and publishes `classroom/temperature` and `classroom/humidity` to Mosquitto in the same JSON format as the other devices. It also publishes `classroom/esp32/status` (`online`, with Last Will `offline`) and forwards `classroom/esp32/led/cmd` to the board. The sensor and the LED are real. Only the link between the board and the broker is a cable. Run it with `python esp32/usb_gateway.py COM5`.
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
- **HTTP**: Node-RED serves a REST API (`/api/status`) and a web page (`/classroom`) on port 1880.

## 7. Storage: InfluxDB

- Organization `classroom`, bucket `air_quality`, **retention 30 days** (set with `DOCKER_INFLUXDB_INIT_RETENTION`).
- Measurements and fields: `classroom_sensors` (`temperature`, `humidity`), `classroom_motion` (`motion`), `classroom_light` (`light_level`), `classroom_events` (`text`, `count`; rule events such as alerts and LED changes).
- **Tags** (used to filter and group): `device_id` and `room_id` on every sensor point, `type` and `event` on events. **Fields** hold the measured values. Tags have a small set of fixed values, so the number of series stays low.
- Each MQTT message becomes one point with the `device_id` and `room_id` of the sender.

## 8. Grafana

Dashboard **Smart Classroom** (provisioned automatically): temperature, humidity, light and occupancy.
Two **alert rules** in the folder "Smart Classroom", sent to the phone through the contact point `ntfy-classroom`:
temperature above 28 C and humidity below 30 %.

![Dashboard](docs/img/dashboard.jpeg)

## 9. How to run

Requirements: Docker Desktop, Git, Python 3.10+.

```bash
git clone https://github.com/Prakriti92/classroom-air-quality-monitoring.git
cd classroom-air-quality-monitoring
cp .env.example .env          # Windows: copy .env.example .env  (then edit the values)
docker compose up -d --build
```

| Service | URL | Login |
|---|---|---|
| Grafana | http://localhost:3000 | `admin` / `admin` |
| Node-RED | http://localhost:1880 | none |
| InfluxDB | http://localhost:8086 | `INFLUX_USER` / `INFLUX_PASSWORD` from `.env` |

Edit `.env` before the first start: set your own InfluxDB password and token, and a private `NTFY_TOPIC` (install the ntfy app and subscribe to that topic to receive notifications).
**Never commit `.env`.**

### Simulator

```bash
python -m venv .venv
.venv\Scripts\Activate.ps1       # Linux/macOS: source .venv/bin/activate
pip install -r requirements.txt
python simulator/classroom_simulator.py live        # normal day
python simulator/classroom_simulator.py demo        # 11-minute demo that triggers all four rules
python simulator/classroom_simulator.py live --no-env   # when the real ESP32 supplies temperature and humidity
```

For the demo, set `INACTIVITY_MIN=2` in `.env` and run `docker compose up -d`, otherwise rule 2 (LED off) needs 15 minutes. The same notification is sent at most once every 30 minutes. To repeat the demo sooner, run `docker compose restart node-red` first.

### ESP32

Wiring, libraries and flashing: see [esp32/README.md](esp32/README.md).
USB bridge (the version we ran): flash `esp32/esp32_usb_bridge/esp32_usb_bridge.ino`, close the Serial Monitor, then run `python esp32/usb_gateway.py COM5` with your own port.
Wi-Fi version: copy `esp32/esp32_classroom/secrets.h.example` to `secrets.h` and enter your Wi-Fi and the laptop's IP address.

## 10. Measurements (Docker on a laptop)

Measured on 2026-12-16 on a Windows laptop (12 logical CPUs) running Docker Desktop with 7.4 GiB of memory available, with the Python simulator running (11 messages every 30 s).

| Measure | Result |
|---|---|
| Messages per second on `classroom/#` | 0.38 msg/s (23 messages in 60 s, `mosquitto_sub -W 60`) |
| Sensor-to-broker delay | about 0.2 s (message timestamp 01:12:30.164, seen at 01:12:30.339; upper bound) |
| Broker-to-InfluxDB delay | not measured separately |
| CPU (mosquitto / node-red / influxdb / grafana) | 0.06 % / 0.00 % / 0.09 % / 2.25 % |
| Memory (mosquitto / node-red / influxdb / grafana) | 5.3 MiB / 56.4 MiB / 81.3 MiB / 595.2 MiB |

During a 60-second capture, 23 messages passed through the broker (two bursts of 11 sensor messages plus the retained LED command), which matches the simulator's 11 messages every 30 seconds. A reading arrived about 0.2 s after its timestamp, measured on the same machine. The four containers together used about 740 MiB of memory and under 3 % CPU, with Grafana the largest (595 MiB). This load is very small, so a Raspberry Pi with enough RAM should be able to run the same stack, although we measured it on a laptop and not on a Pi.

## 11. Dataset for the ML course

- File: `dataset/classroom_dataset.csv` (94,021 rows, long format), generated with `simulator/classroom_simulator.py dataset`.
- **The data is 100 % simulated**: 3 full simulated days (2026-12-14 to 2026-12-16, UTC), not recordings from the real ESP32. The simulator is seeded, so the file can be reproduced. Real readings stored in InfluxDB can be exported separately with `scripts/export_dataset.py`.
- Columns, units and labels: [docs/DATA_DICTIONARY.md](docs/DATA_DICTIONARY.md).
- Ideas for machine learning (occupancy classification, anomaly detection, temperature forecasting): [docs/ML_IDEAS.md](docs/ML_IDEAS.md).

## 12. Repository layout

```
docker-compose.yml     the whole stack
.env.example           settings template (no secrets)
mosquitto/             broker configuration
node-red/              Dockerfile, flows (seeded on first start), start script
grafana/               provisioning (data source, dashboard, alerts) and dashboard JSON
simulator/             Python simulator (live, demo, dataset modes)
esp32/                 ESP32 sketches (Wi-Fi version and USB bridge), usb_gateway.py, wiring guide
scripts/               dataset export script
dataset/ docs/         CSV, data dictionary, ML ideas, dashboard export, images
```

## 13. Team

| Member | Work |
|---|---|
| Prakriti | Docker stack, Node-RED rules, Grafana, simulator, dataset |
| Artemis | ESP32 hardware (DHT11 + LED), measurements, presentation (hardware part) |
