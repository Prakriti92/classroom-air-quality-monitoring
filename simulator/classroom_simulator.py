#!/usr/bin/env python3
"""Smart Classroom simulator: 4 motion + 5 light devices (+ optional simulated temp/humidity).

Modes
  live      publish to MQTT every 30 s, following the real wall-clock schedule
  demo      live, but a scripted 11-minute cycle that exercises every automation rule
  dataset   no MQTT: simulate N days instantly and write a labelled CSV

Examples
  python simulator/classroom_simulator.py live
  python simulator/classroom_simulator.py live --no-env          # real ESP32 provides temp/humidity
  python simulator/classroom_simulator.py demo --no-env
  python simulator/classroom_simulator.py dataset --days 3 --seed 42 --out dataset/classroom_dataset.csv
"""
import argparse, csv, json, math, os, random, time
from datetime import datetime, timedelta, timezone

ROOM = "room101"
STEP_S = 30
MOTION_IDS = [f"motion{i}" for i in range(1, 5)]
LIGHT_IDS = [f"light{i}" for i in range(1, 6)]
# per-sensor characteristics: detection probability when occupied, window exposure of light sensors
MOTION_P = dict(zip(MOTION_IDS, (0.85, 0.75, 0.65, 0.55)))
WINDOW = dict(zip(LIGHT_IDS, (1.0, 0.85, 0.6, 0.4, 0.25)))
LECTURES = [(8, 0, 10, 0), (10, 15, 12, 15), (13, 30, 15, 30), (15, 45, 17, 45)]
LIGHT_THRESHOLD = 300
INACTIVITY_S = 15 * 60


class Classroom:
    """Physical model of the room. All randomness comes from self.rng (seedable)."""

    def __init__(self, seed=None):
        self.rng = random.Random(seed)
        self.temp = 20.0
        self.hum = 45.0
        self.day_key = None
        self.lectures_held = []
        self.people = 0
        self.last_motion_t = None   # for the lighting-action label
        self.anomaly = {}           # active anomalies: kind -> end datetime
        self.outage = {}            # device -> end datetime
        self.drift_t = 0.0          # slow temperature sensor drift (C)
        self.drift_h = 0.0          # slow humidity sensor drift (%RH)

    # ---- per-day randomness -------------------------------------------------
    def _new_day(self, t):
        r = self.rng
        self.day_key = t.date()
        self.weekday = t.weekday() < 5
        self.cloud = r.uniform(0.25, 1.0)        # 1 = clear sky, 0.25 = very overcast
        self.warm = r.choice([0, 0, 0, 1, 3, 5])  # extra degrees: warm days produce >28 C events
        self.lectures_held = [self.weekday and r.random() < 0.85 for _ in LECTURES]
        self.attendance = [r.randint(10, 32) for _ in LECTURES]
        self.anomaly_plan = {}
        if r.random() < 0.5:
            self.anomaly_plan["temp_spike"] = t.replace(hour=r.randint(9, 16), minute=0, second=0)
        if r.random() < 0.5:
            self.anomaly_plan["hum_drop"] = t.replace(hour=r.randint(9, 16), minute=0, second=0)
        if r.random() < 0.3:
            self.anomaly_plan["light_stuck"] = t.replace(hour=r.randint(9, 16), minute=0, second=0)
        self.anomaly_plan = {k: v for k, v in self.anomaly_plan.items() if v >= t}

    def _people_at(self, t):
        h = t.hour + t.minute / 60
        for i, (a, b, c, d) in enumerate(LECTURES):
            if self.lectures_held[i] and a + b / 60 - 0.1 <= h < c + d / 60:
                return self.attendance[i]
        # breaks on weekdays: a few people wandering in and out
        if self.weekday and 8 <= h < 18 and self.rng.random() < 0.15:
            return self.rng.randint(1, 4)
        return 0

    @staticmethod
    def daylight(t):
        h = t.hour + t.minute / 60
        return max(0.0, math.sin(math.pi * (h - 7.5) / 9.5)) * 700 if 7.5 <= h <= 17 else 0.0

    # ---- one simulation step --------------------------------------------------
    def step(self, t, force=None):
        """Advance to time t. `force` (demo mode) = dict(people=, dark=bool, hot=bool, dry=bool)."""
        r = self.rng
        if self.day_key != t.date():
            self._new_day(t)
        people = self._people_at(t) if force is None else force.get("people", 0)
        self.people = people

        # temperature / humidity: first-order lag towards a target that depends on people
        t_target = 19.0 + self.warm + 0.17 * people
        h_target = 42.0 + 0.45 * people
        if force and force.get("hot"):
            t_target = 31.0
        k = STEP_S / (40 * 60) if force is None else STEP_S / (4 * 60)   # demo reacts faster
        if force and force.get("hot"):
            k = 0.6
        k_h = k
        if force and force.get("dry"):
            h_target, k_h = 22.0, 0.6
        self.temp += (t_target - self.temp) * k + r.gauss(0, 0.03)
        self.hum += (h_target - self.hum) * k_h + r.gauss(0, 0.15)

        self.drift_t += 0.03 * STEP_S / 86400
        self.drift_h += 0.05 * STEP_S / 86400
        # anomalies
        for kind, start in list(self.anomaly_plan.items()):
            if t >= start:
                self.anomaly[kind] = t + timedelta(minutes=r.randint(10, 25))
                del self.anomaly_plan[kind]
        self.anomaly = {k: e for k, e in self.anomaly.items() if t < e}
        temp_out = self.temp + (6 if "temp_spike" in self.anomaly else 0)
        hum_out = 20 + r.random() * 6 if "hum_drop" in self.anomaly else self.hum

        # motion sensors
        motion = {}
        for d in MOTION_IDS:
            p = MOTION_P[d] if people > 0 else 0.0003
            motion[d] = r.random() < p

        # light sensors (ambient daylight only: the room lights are deliberately off)
        dl = self.daylight(t) * self.cloud
        if force and "dark" in force:
            dl = 40.0 if force["dark"] else 1000.0   # bright: average clearly above 350 lux
        light = {d: max(0.0, dl * WINDOW[d] + 25 + r.gauss(0, 12)) for d in LIGHT_IDS}
        if "light_stuck" in self.anomaly:
            light["light3"] = 0.0

        # labels (what the automation SHOULD conclude from the sensor values)
        if any(motion.values()):
            self.last_motion_t = t
        recent = self.last_motion_t is not None and (t - self.last_motion_t).total_seconds() < INACTIVITY_S
        avg_light = sum(light.values()) / len(light)
        labels = {
            "occupied": int(people > 0),
            "people": people,
            "lighting_action": "LED_ON" if recent and avg_light < LIGHT_THRESHOLD else "LED_OFF",
            "comfort_alert": int(recent and temp_out > 28),
            "humidity_alert": int(hum_out < 30 or hum_out > 70),
            "anomaly": int(bool(self.anomaly)),
        }
        readings = {"temperature": round(temp_out + self.drift_t + r.gauss(0, 0.1), 1),
                    "humidity": round(min(100, max(0, hum_out + self.drift_h + r.gauss(0, 0.4))), 1),
                    "motion": motion, "light": {d: round(v) for d, v in light.items()}}
        return readings, labels

    def device_down(self, device, t):
        """~1 % random loss per message, plus rare 10-minute outages of a whole device."""
        if device in self.outage and t < self.outage[device]:
            return True
        self.outage.pop(device, None)
        if self.rng.random() < 0.00005:
            self.outage[device] = t + timedelta(minutes=10)
            return True
        return self.rng.random() < 0.01


# ---- demo script: 11-minute loop, one phase per line -----------------------------------
DEMO = [  # (minutes, force-dict, what you should see)
    (2, dict(people=0, dark=True), "empty + dark  -> LED stays OFF"),
    (1, dict(people=20, dark=False), "occupied + bright -> LED OFF"),
    (3, dict(people=20, dark=True), "occupied + dark -> LED ON  (rule 1)"),
    (2, dict(people=20, dark=True, hot=True), "occupied + hot -> temperature notification (rule 3)"),
    (2, dict(people=20, dark=True, dry=True), "occupied + dry air -> humidity notification (rule 4)"),
    (1, dict(people=0, dark=True), "everyone left -> LED OFF after INACTIVITY_MIN (rule 2)"),
]


def demo_force(elapsed_s):
    cycle = sum(m for m, _, _ in DEMO) * 60
    e = elapsed_s % cycle
    for m, f, text in DEMO:
        if e < m * 60:
            return f, text
        e -= m * 60


# ---- publishing helpers ---------------------------------------------------------------
def messages(readings, ts, no_env):
    """Yield (topic, payload) for every device. Payloads contain ONLY what a real sensor knows."""
    iso = ts.isoformat()
    if not no_env:
        yield "classroom/temperature", dict(device_id="environment01", room_id=ROOM, timestamp=iso, temperature=readings["temperature"])
        yield "classroom/humidity", dict(device_id="environment01", room_id=ROOM, timestamp=iso, humidity=readings["humidity"])
    # light before motion: when the room becomes occupied, the rules already know the current light level
    for d, v in readings["light"].items():
        yield f"classroom/light/{d}", dict(device_id=d, room_id=ROOM, timestamp=iso, light_level=v)
    for d, v in readings["motion"].items():
        yield f"classroom/motion/{d}", dict(device_id=d, room_id=ROOM, timestamp=iso, motion=v)


def device_of(topic):
    return "environment01" if topic.endswith(("temperature", "humidity")) else topic.rsplit("/", 1)[-1]


def run_live(args):
    import paho.mqtt.client as mqtt
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="classroom-python-simulator")
    client.connect(args.broker, args.port, 60)
    client.loop_start()
    room = Classroom(args.seed)
    t0 = time.time()
    print(f"[{args.mode}] publishing every {STEP_S}s to {args.broker}:{args.port}  (Ctrl+C to stop)")
    try:
        while True:
            now = datetime.now(timezone.utc).astimezone()
            force, note = (None, "")
            if args.mode == "demo":
                force, note = demo_force(time.time() - t0)
            readings, labels = room.step(now.replace(tzinfo=None), force)
            sent = 0
            for topic, payload in messages(readings, now, args.no_env):
                if room.device_down(device_of(topic), now):
                    continue
                client.publish(topic, json.dumps(payload), qos=1)
                sent += 1
            print(f"{now:%H:%M:%S} sent={sent:2d} people={labels['people']:2d} T={readings['temperature']} "
                  f"H={readings['humidity']} light~{sum(readings['light'].values())//5} {note}")
            time.sleep(STEP_S)
    except KeyboardInterrupt:
        print("stopped")
    finally:
        client.loop_stop(); client.disconnect()


def run_dataset(args):
    """One row per reading, UTC timestamps. A lost reading simply has no row (see docs/DATA_DICTIONARY.md)."""
    room = Classroom(args.seed)
    start = datetime.strptime(args.start, "%Y-%m-%d")      # interpreted as UTC
    steps = args.days * 24 * 3600 // STEP_S
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    cols = ["timestamp", "device_id", "device_type", "room_id", "metric", "value", "unit",
            "occupied", "people", "lighting_action", "comfort_alert", "humidity_alert", "anomaly"]
    rows = 0
    with open(args.out, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(cols)
        for i in range(steps):
            t = start + timedelta(seconds=i * STEP_S)
            rd, lb = room.step(t)
            ts = t.strftime("%Y-%m-%dT%H:%M:%SZ")
            tail = [lb["occupied"], lb["people"], lb["lighting_action"], lb["comfort_alert"], lb["humidity_alert"], lb["anomaly"]]
            items = [("environment01", "environment", "temperature", rd["temperature"], "degC"),
                     ("environment01", "environment", "humidity", rd["humidity"], "percent_rh")]
            items += [(d, "motion", "motion", int(rd["motion"][d]), "bool") for d in MOTION_IDS]
            items += [(d, "light", "light_level", rd["light"][d], "lux") for d in LIGHT_IDS]
            for dev, typ, metric, val, unit in items:
                if room.device_down(dev + metric, t):
                    continue
                w.writerow([ts, dev, typ, ROOM, metric, val, unit] + tail)
                rows += 1
    print(f"wrote {rows} rows ({args.days} days, 10 devices, UTC) to {args.out}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("mode", choices=["live", "demo", "dataset"])
    ap.add_argument("--broker", default=os.getenv("MQTT_HOST", "localhost"))
    ap.add_argument("--port", type=int, default=1883)
    ap.add_argument("--no-env", action="store_true", help="do not simulate temperature/humidity (real ESP32 does it)")
    ap.add_argument("--seed", type=int, default=None)
    ap.add_argument("--days", type=int, default=3)
    ap.add_argument("--start", default="2026-12-14", help="first day of the dataset, UTC (a Monday)")
    ap.add_argument("--out", default="dataset/classroom_dataset.csv")
    a = ap.parse_args()
    run_dataset(a) if a.mode == "dataset" else run_live(a)
