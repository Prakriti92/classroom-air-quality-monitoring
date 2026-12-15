"""Turn the Grafana 'export for sharing' file into a provisionable dashboard.

Usage (from the repo root):
    python scripts/prepare_dashboard.py

Reads  docs/grafana-dashboard.json
Writes grafana/dashboards/smart-classroom.json
(data source placeholders like ${DS_INFLUXDB} are replaced by the fixed data source uid).
"""
import json
import pathlib
import sys

DS_UID = "eg6d89la1xxc0d"
SRC = pathlib.Path("docs/grafana-dashboard.json")
DST = pathlib.Path("grafana/dashboards/smart-classroom.json")


def fix(node):
    if isinstance(node, dict):
        ds = node.get("datasource")
        if isinstance(ds, (dict, str)):
            node["datasource"] = {"type": "influxdb", "uid": DS_UID}
        for k, v in node.items():
            if k != "datasource":
                fix(v)
    elif isinstance(node, list):
        for v in node:
            fix(v)


def main():
    if not SRC.exists():
        sys.exit(f"{SRC} not found. Run this from the repo root.")
    d = json.loads(SRC.read_text(encoding="utf-8"))
    for key in ("__inputs", "__requires", "__elements"):
        d.pop(key, None)
    fix(d)
    d["id"] = None
    DST.parent.mkdir(parents=True, exist_ok=True)
    DST.write_text(json.dumps(d, indent=2), encoding="utf-8")
    panels = len(d.get("panels", []))
    print(f"wrote {DST} ({panels} panels, title={d.get('title')!r}, uid={d.get('uid')!r})")


if __name__ == "__main__":
    main()
