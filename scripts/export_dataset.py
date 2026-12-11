#!/usr/bin/env python3
"""Export what the REAL system stored in InfluxDB to one CSV (all devices, 1 row per timestamp+device).
   python scripts/export_dataset.py --days 7 --out dataset/influx_export.csv
Uses only the standard library. Token is read from INFLUX_TOKEN (same as .env)."""
import argparse, os, urllib.request

ap = argparse.ArgumentParser()
ap.add_argument("--url", default="http://localhost:8086")
ap.add_argument("--token", default=os.getenv("INFLUX_TOKEN", ""))
ap.add_argument("--days", type=int, default=7)
ap.add_argument("--out", default="dataset/influx_export.csv")
a = ap.parse_args()
flux = f'''
from(bucket: "air_quality") |> range(start: -{a.days}d)
  |> filter(fn: (r) => r._measurement == "classroom_sensors" or r._measurement == "classroom_motion" or r._measurement == "classroom_light")
  |> keep(columns: ["_time", "_measurement", "_field", "_value", "device_id", "room_id"])
'''
req = urllib.request.Request(a.url + "/api/v2/query?org=classroom", data=flux.encode(), method="POST", headers={
    "Authorization": "Token " + a.token, "Content-Type": "application/vnd.flux", "Accept": "application/csv"})
os.makedirs(os.path.dirname(a.out) or ".", exist_ok=True)
with urllib.request.urlopen(req) as r, open(a.out, "wb") as f:
    f.write(r.read())
print("saved", a.out)
