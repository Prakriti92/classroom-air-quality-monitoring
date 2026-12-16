# Data dictionary - `dataset/classroom_dataset.csv`

One row per sensor reading. Timestamps are **UTC**. Sampling: one reading per device every 30 s.
Current file: 3 days (2026-12-14 Monday to 2026-12-16 Wednesday), 94,021 rows, 10 devices, 1 room. Reproduce with
`python simulator/classroom_simulator.py dataset --days 3 --seed 42 --out dataset/classroom_dataset.csv`.

**Source of the data: 100 % simulated** (Python model in `simulator/classroom_simulator.py`). Real ESP32 readings can be exported separately with
`scripts/export_dataset.py` (InfluxDB export). Do not mix the two without using the `device_id` column.

## Columns
| Column | Type | Unit / values | Description |
|---|---|---|---|
| `timestamp` | ISO 8601, UTC | e.g. `2026-12-14T08:00:30Z` | Time of the reading. |
| `device_id` | string | `environment01`, `motion1`..`motion4`, `light1`..`light5` | Device that produced the reading (10 devices). |
| `device_type` | string | `environment`, `motion`, `light` | 3 device kinds. `environment` models the ESP32 + DHT11. |
| `room_id` | string | `room101` | Classroom. |
| `metric` | string | `temperature`, `humidity`, `motion`, `light_level` | What `value` means. |
| `value` | number | see below | The reading. |
| `unit` | string | `degC`, `percent_rh`, `bool`, `lux` | Unit of `value`. |
| `occupied` | 0/1 | label | Ground truth: at least one person in the room at that time. |
| `people` | int | 0 - 32 | Ground truth: number of people in the room. |
| `lighting_action` | string | `LED_ON` / `LED_OFF` | Label: what rule 1+2 should decide at that time (motion in the last 15 min AND average light < 300 lux). |
| `comfort_alert` | 0/1 | label | Rule 3: temperature > 28 C while the room is occupied (motion in the last 15 min). |
| `humidity_alert` | 0/1 | label | Rule 4: humidity < 30 % or > 70 %. |
| `anomaly` | 0/1 | label | 1 while an injected fault is active (see below). |

The label columns are room-level, so they repeat on every row that shares a timestamp.

## Value ranges
| metric | range in file | notes |
|---|---|---|
| temperature | 18.3 - 32.8 degC | Daily cycle + occupancy heating + warm days; includes injected spikes. |
| humidity | 19.1 - 58.3 %RH | Rises with occupancy; includes injected dry episodes. |
| motion | 0 or 1 | 1 = a motion detection in the 30 s window. Each of 4 sensors has its own detection probability (0.55 - 0.85 when occupied, 0.0003 false positive when empty). |
| light_level | about 0 - 700 lux | Daylight only (room lights off): sine curve between 07:30 and 17:00 UTC, scaled by a per-day cloud factor (0.25 - 1.0) and a per-sensor window exposure (0.25 - 1.0). |

## How the simulator models reality
- **Occupancy:** weekdays have 4 lecture slots (08:00-10:00, 10:15-12:15, 13:30-15:30, 15:45-17:45 UTC), each held with probability 0.85 and 10-32 students. Short random visits (1-4 people) happen in breaks. Weekends are empty.
- **Temperature / humidity:** first-order lag (time constant 40 min) towards a target that depends on the number of people and on a per-day warm offset (0, 1, 3 or 5 degC); Gaussian sensor noise (sigma 0.1 degC / 0.4 %RH); slow sensor **drift** (+0.03 degC and +0.05 %RH per day).
- **Daily cycle:** the daylight curve and the lecture schedule repeat every day.

## Faults and missing values
- **Injected anomalies** (label `anomaly = 1`, each lasting 10-25 min, planned at a random hour per day): temperature spike (+6 degC), humidity drop (to 20-26 %RH), stuck light sensor (`light3` reads 0).
- **Missing values:** each message is lost with probability 1 %, and a device has rare 10-minute outages. A missing reading has **no row** (it is not filled with NaN or zero). The temperature series is missing about 0.9 % of its expected points, humidity about 1.2 %. Resample or interpolate before modelling if you need a regular grid.
- **Duplicates:** none (checked: no repeated `timestamp` + `device_id` + `metric`).

## Possible ML questions (Machine Learning for IoT, semester 2)
1. **Occupancy classification:** predict `occupied` from the light and motion readings (labels provided).
2. **Anomaly detection:** detect the injected temperature spikes, humidity drops and stuck sensor (`anomaly` label).
3. **Forecasting:** predict the classroom temperature for the next 1-2 hours from the past readings and the occupancy.
