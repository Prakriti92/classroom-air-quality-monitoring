# Smart Classroom - how to finish the project

## 0. What I found in your ZIP (read this first)

| Finding | Why it matters | Fix |
|---|---|---|
| Your progress document is about **CO2**, but the project proposal has no CO2 sensor (DHT22 cannot measure it). | The final report and demo must match the proposal. | Drop CO2 everywhere. Done in the new simulator and flows. Rename the repo/README to "Smart Classroom". |
| The `Save Classroom Readings` node is **disabled** in `classroom_flows_backup.json`, and that "Flow 1" tab also injects random fake CO2 data. | It is a leftover test tab and a likely source of the "Configuration missing" message. | Delete "Flow 1". Use the new `flows_smart_classroom.json`. |
| Node-RED **credentials (the InfluxDB token) are not part of a flow export**, and `node-red/data/flows_cred.json` in the ZIP is empty. | After a re-import the InfluxDB config node has no token. That is my best guess for the write errors; ECONNRESET can also come from WSL/Docker Desktop freezing. I cannot confirm it from here. | After import, open any InfluxDB node, edit the config, paste the token, Deploy. If errors persist, send me `docker logs classroom-influxdb`. |
| The old simulator put a global `occupied` flag in every motion message and flipped it randomly every 30 s. | A real PIR only knows "motion". With random flipping, "no motion for 15 min" can never happen, so rule 2 could never be demonstrated. | New simulator: lecture schedule, motion only. Occupancy is derived in Node-RED = "motion in the last 15 min". |
| The old alert flows ignore occupancy (rule 3), have no cool-down (a notification every 30 s) and only print to Debug. | Rule 3 is "temperature > 28 while occupied". No notification service exists yet. | New decision engine, plus push notifications through ntfy. |
| Missing entirely: ESP32 firmware, REST/web interface, dataset, dashboard, README. | All are in the proposal. | Provided or described below. |
| `docker-compose.yml` has the InfluxDB password and token in plain text, committed in git history (commit 23808ac). | Fine for a classroom project, but do not reuse those values anywhere. | New compose reads `.env`. |
| `node-red/data/` is empty and unused (flows live in the Docker volume `nodered_data`). | Confusing. | Delete the folder. Keep the exported flow JSON in git instead. |

**Gotcha:** `DOCKER_INFLUXDB_INIT_*` only works on the *first* start of an empty volume. On your laptop, put your **existing** token/password into `.env` (`classroom-dev-token-change-me`, `ClassroomDev2026!`). Do not run `docker compose down -v`. On a fresh Raspberry Pi, choose new values.

## 1. Plan (about 10-12 working hours in total)

### Step 1 - Get data flowing into InfluxDB (1-2 h)
1. Copy the files from the ZIP into your project: `docker-compose.yml`, `node-red/Dockerfile`, `.env.example`, `simulator/`, `scripts/`, `requirements.txt`, `README.md`, `node-red/flows_smart_classroom.json`.
2. `copy .env.example .env`, fill it in (see the gotcha above). `docker compose up -d --build`.
3. Node-RED (http://localhost:1880) -> menu -> Import -> select `flows_smart_classroom.json` -> **Replace**. Before that, delete the old tabs, including "Flow 1".
4. Open an InfluxDB out node -> pencil next to the server -> Token = your `INFLUX_TOKEN`. URL is `http://influxdb:8086`. Deploy.
5. Run `python simulator/classroom_simulator.py live`. Within a minute, Data Explorer in InfluxDB (http://localhost:8086) must show `classroom_motion`, `classroom_light` and `classroom_sensors`.
**Done when:** you can see the last 5 minutes of all three measurements and the ingestion tab shows no red status.

### Step 2 - Automation, alerts and the REST page (1-2 h)
1. Install the **ntfy** app on your phone, subscribe to the topic you put in `NTFY_TOPIC`. (Alternative: a Telegram bot, which needs an extra palette node.)
2. Test with the demo scenario: `python simulator/classroom_simulator.py demo` (without `--no-env`, because the "hot" phase needs the simulated temperature), and set `INACTIVITY_MIN=2` in `.env` (then `docker compose up -d`).
3. Watch http://localhost:1880/classroom and the Node-RED Debug sidebar. The 8-minute loop prints what you should see: empty -> LED OFF, occupied+dark -> **ON**, bright -> OFF, hot -> **notification**, everyone leaves -> OFF after 2 min.
4. Test the API: `curl localhost:1880/api/status` and `curl -X POST localhost:1880/api/led -H "Content-Type: application/json" -d "{\"mode\":\"ON\"}"`.
**Done when:** you see the LED ON/OFF commands in `mosquitto_sub -t "classroom/#" -v` and a push notification arrives on your phone.

### Step 3 - ESP32 (2-3 h, the part with real hardware)
1. Arduino IDE: install the ESP32 board package and the libraries listed at the top of `esp32/esp32_classroom/esp32_classroom.ino`.
2. Wire DHT22 data -> GPIO 4, LED (with 220 ohm resistor) -> GPIO 26.
3. Edit WiFi and `MQTT_HOST`. On your laptop, MQTT_HOST is your PC's LAN IP (`ipconfig`). Windows Firewall must allow port 1883 and the ESP32 must be on the same network. Many university/eduroam networks isolate clients, so use a phone hotspot or a router of your own.
4. Upload; the Serial Monitor (115200) should print `T=.. H=..`. Check with `docker exec -it classroom-mosquitto mosquitto_sub -t "classroom/#" -v`.
5. From now on run the simulator with `--no-env`.
6. Close the loop: `curl -X POST ... {"mode":"ON"}` must light the LED, and `classroom/esp32/led/state` must say `ON`.
This sketch is **untested on hardware** (I cannot flash an ESP32 here). If it does not compile, send me the error. Pin numbers are yours to change.
**Done when:** the ESP32 LED follows the automation, and unplugging the ESP32 produces `offline` on `classroom/esp32/status`.

### Step 4 - Grafana dashboard (2 h)
Panels (data source = your InfluxDB, language **Flux**, org `classroom`, bucket `air_quality`). Use `v.timeRangeStart`, `v.timeRangeStop` and `v.windowPeriod` so the dashboard follows the time picker. These queries are untested against your database; if one fails, send me the error.

| Panel | Type | Flux |
|---|---|---|
| Temperature | Time series + Stat | `from(bucket:"air_quality") \|> range(start: v.timeRangeStart, stop: v.timeRangeStop) \|> filter(fn:(r)=> r._measurement=="classroom_sensors" and r._field=="temperature") \|> aggregateWindow(every: v.windowPeriod, fn: mean, createEmpty:false)` (add a threshold line at 28) |
| Humidity | Time series | same with `humidity` (thresholds 30 and 70) |
| Light | Time series | `... r._measurement=="classroom_light" and r._field=="light_level" ... fn: mean` (one line per device) |
| Occupancy | State timeline | `... r._measurement=="classroom_motion" \|> group() \|> aggregateWindow(every: 1m, fn: max, createEmpty:false)` (value mapping 0=Empty, 1=Motion) |
| Events and alerts | Table or Logs | `... r._measurement=="classroom_events" and r._field=="text"` (tags `type` and `event`: LED ON/OFF, alert, device) |
| Device status | Table | last point per device in the last 10 min: `from(bucket:"air_quality") \|> range(start:-10m) \|> filter(fn:(r)=> r._measurement=="classroom_motion" or r._measurement=="classroom_light" or r._measurement=="classroom_sensors") \|> group(columns:["device_id"]) \|> last()` and show `_time` per device. |

Export the dashboard JSON (Share -> Export) and commit it to `docs/grafana-dashboard.json`.

### Step 5 - Dataset (30 min)
- `dataset/classroom_dataset.csv` in the ZIP is **7 simulated days**, 30 s steps, 20,160 rows, with labels `occupied`, `people`, `lighting_action`, `comfort_alert`, `humidity_alert`, `anomaly`. Empty cells are missing readings (about 1-2 %). Seed 42 makes it reproducible.
- Also let the live system run for a few hours with the real ESP32, then `python scripts/export_dataset.py --days 1` to export what InfluxDB actually stored. Mention in the report which part of the data is real (ESP32) and which is simulated.
- A cheap, credible extra: train a small classifier (scikit-learn) that predicts `occupied` from the light + motion columns, or detect anomalies. The proposal says the dataset "can support" this; you do not have to do it.

### Step 6 - Experiments for the report (2 h)
1. **Rule correctness:** replay the demo scenario and screenshot the Debug sidebar, the phone notification and the LED.
2. **Rule accuracy offline:** compare the `lighting_action` label of the CSV with the decisions of your rule (small Python script). Report the percentage and why it differs (hysteresis, stale data).
3. **Failure test:** `docker stop classroom-mosquitto` for 2 minutes, then start it. The ESP32 must reconnect (Serial Monitor) and `Device offline` alerts must appear and clear.
4. **Latency:** publish timestamp vs the InfluxDB `_time` of the same point (a few seconds at most).
5. **Fallback from the Risks section:** unplug the ESP32 and run `live` without `--no-env`: the pipeline keeps working.

### Step 7 - Raspberry Pi deployment (1-2 h, last)
Install Docker on the Pi (`curl -fsSL https://get.docker.com | sh`), `git clone` your repo, create `.env` with **new** values, `docker compose up -d --build` (all four images support ARM64), import the flows, enter the token, and point the ESP32 `MQTT_HOST` at the Pi's IP. Run the simulator on the Pi too (or on a laptop with `--broker <pi-ip>`). The proposal says the services run on the Pi, so do this at least once before the demo.

### Step 8 - Documentation and repo hygiene
- `git add -A && git commit` the new files. Delete `node-red/data/`, `test_mqtt.py` (or move it to `scripts/`), and put the Node-RED export in git every time you change flows.
- README (provided), `docs/architecture.md` (diagram + rule table), screenshots in `docs/screenshots/`.
- If the course asks for security: the cheapest real step is a Mosquitto password file (`allow_anonymous false`, `password_file`) plus username/password in the ESP32, Node-RED and simulator. TLS is the bigger step.

## 2. Things to be able to explain (viva)
- Why occupancy is *derived* in Node-RED from motion events instead of being sent by the device.
- Why the LED rule has two thresholds (300 / 350): hysteresis avoids flicker.
- Why notifications have a cool-down, and why stale sensor values (older than 3 min) are ignored.
- Retained MQTT command + last-will: what the ESP32 does after a reboot.
- Which devices are real (1 ESP32) and which are simulated (9), and what the simulator models.
- Limits: the "LED" is an indicator for the lighting decision, not a real lighting controller. Override via the web page does not expire by itself: set it back to AUTO.
