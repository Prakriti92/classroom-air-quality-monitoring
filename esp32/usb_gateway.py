import json, sys, datetime
import serial
import paho.mqtt.client as mqtt

PORT = sys.argv[1] if len(sys.argv) > 1 else "COM5"
ser = serial.Serial(PORT, 115200, timeout=1)

def now():
    return datetime.datetime.now().astimezone().isoformat()

def on_message(client, userdata, msg):
    cmd = msg.payload.decode().strip()
    try:
        cmd = json.loads(cmd)["state"]
    except Exception:
        pass
    cmd = str(cmd).upper()
    if cmd in ("ON", "OFF"):
        ser.write((cmd + "\n").encode())
        client.publish("classroom/esp32/led/state", cmd, retain=True)

try:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="esp32-usb-gateway")
except AttributeError:
    client = mqtt.Client(client_id="esp32-usb-gateway")
client.will_set("classroom/esp32/status", "offline", qos=1, retain=True)
client.on_message = on_message
client.connect("localhost", 1883)
client.subscribe("classroom/esp32/led/cmd", 1)
client.publish("classroom/esp32/status", "online", qos=1, retain=True)
client.loop_start()

base = {"device_id": "environment01", "room_id": "room101"}
while True:
    line = ser.readline().decode(errors="ignore").strip()
    if not line.startswith("{"):
        continue
    try:
        d = json.loads(line)
    except ValueError:
        continue
    client.publish("classroom/temperature", json.dumps({**base, "timestamp": now(), "temperature": d["t"]}))
    client.publish("classroom/humidity", json.dumps({**base, "timestamp": now(), "humidity": d["h"]}))
    print(d)