# Smart Classroom - intelligent classroom monitoring and energy saving

Group: Artemis MORADI KAKAVAND, Prakriti ADHIKARI - Path A (low-rate data)

ESP32 (DHT22 + LED) and Python simulators (4 motion, 5 light) -> MQTT (Mosquitto) -> Node-RED -> InfluxDB -> Grafana.
Node-RED applies the automation rules, commands the ESP32 LED over MQTT, pushes notifications (ntfy) and exposes a REST API + web page.

## Run
```
cp .env.example .env          # then edit the values
docker compose up -d --build
python -m venv .venv && .venv\Scripts\activate && pip install -r requirements.txt     # Linux: source .venv/bin/activate
python simulator/classroom_simulator.py live            # all 10 devices simulated
python simulator/classroom_simulator.py live --no-env   # real ESP32 supplies temperature/humidity
python simulator/classroom_simulator.py demo --no-env   # 8-minute scripted cycle for the live demo
python simulator/classroom_simulator.py dataset --days 7 --out dataset/classroom_dataset.csv
```
Node-RED http://HOST:1880 (import `node-red/flows_smart_classroom.json`, then set the InfluxDB token in the config node) -
Grafana http://HOST:3000 - web page http://HOST:1880/classroom - API `GET /api/status`, `POST /api/led {"mode":"ON|OFF|AUTO"}`

## MQTT topics
| Topic | Direction | Payload |
|---|---|---|
| `classroom/temperature`, `classroom/humidity` | device -> broker | `{"device_id","room_id","temperature"}` / `{...,"humidity"}` |
| `classroom/motion/{id}` | device -> broker | `{"device_id","room_id","motion":true}` |
| `classroom/light/{id}` | device -> broker | `{"device_id","room_id","light_level":123}` |
| `classroom/esp32/led/cmd` | Node-RED -> ESP32 (retained) | `{"state":"ON","reason":"..."}` |
| `classroom/esp32/led/state` | ESP32 -> broker (retained) | `ON` / `OFF` (acknowledgement) |
| `classroom/esp32/status` | ESP32 -> broker (retained, last will) | `online` / `offline` |

## Automation rules
1. occupied (motion in the last 15 min) and average light < 300 -> LED ON (turns OFF again above 350: hysteresis)
2. no motion for 15 min -> LED OFF
3. temperature > 28 C while occupied -> notification
4. humidity < 30 % or > 70 % -> notification
Extras: device-offline detection (3 min), 30 min notification cool-down, manual override from the web page.

Simulated devices are labelled as such in all reports: realistic lecture schedule, daylight curve, sensor noise, ~1 % lost messages, rare 10-minute outages and injected anomalies.
