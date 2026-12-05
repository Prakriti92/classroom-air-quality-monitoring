
import json
import random
import time
from datetime import datetime, timezone

import paho.mqtt.client as mqtt

# MQTT configuration
BROKER = "localhost"
PORT = 1883
INTERVAL = 30

ROOM_ID = "room101"

# Simulated devices
MOTION_SENSORS = [f"motion{i}" for i in range(1, 5)]
LIGHT_SENSORS = [f"light{i}" for i in range(1, 6)]

# Initial classroom conditions
temperature = 23.0
humidity = 55.0
co2 = 600


def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code == 0:
        print("Connected to Mosquitto MQTT broker!")
    else:
        print(f"MQTT connection failed: {reason_code}")


client = mqtt.Client(
    mqtt.CallbackAPIVersion.VERSION2,
    client_id="classroom-python-simulator"
)
client.on_connect = on_connect


def publish_reading(topic, payload):
    message = json.dumps(payload)
    result = client.publish(topic, message, qos=1)

    if result.rc == mqtt.MQTT_ERR_SUCCESS:
        print(f"Published: {topic} -> {message}")
    else:
        print(f"Publish failed: {topic}")


def simulate_classroom():
    global temperature, humidity, co2

    # Simulate classroom occupancy
    occupied = random.random() < 0.65

    # Simulate environmental changes
    temperature += random.uniform(-0.2, 0.2)
    temperature = max(18, min(32, temperature))

    humidity += random.uniform(-0.8, 0.8)
    humidity = max(20, min(85, humidity))

    if occupied:
        co2 += random.randint(10, 35)
    else:
        co2 -= random.randint(10, 30)

    co2 = max(400, min(2500, co2))

    timestamp = datetime.now(timezone.utc).isoformat()

    # Publish temperature
    publish_reading(
        "classroom/temperature",
        {
            "device_id": "environment01",
            "room_id": ROOM_ID,
            "timestamp": timestamp,
            "temperature": round(temperature, 1)
        }
    )

    # Publish humidity
    publish_reading(
        "classroom/humidity",
        {
            "device_id": "environment01",
            "room_id": ROOM_ID,
            "timestamp": timestamp,
            "humidity": round(humidity, 1)
        }
    )

    # Publish motion readings
    for device_id in MOTION_SENSORS:
        motion = occupied and random.random() < 0.8

        publish_reading(
            f"classroom/motion/{device_id}",
            {
                "device_id": device_id,
                "room_id": ROOM_ID,
                "timestamp": timestamp,
                "motion": motion,
                "occupied": occupied
            }
        )

    # Publish light readings
    for device_id in LIGHT_SENSORS:
        light_level = random.randint(100, 800)

        publish_reading(
            f"classroom/light/{device_id}",
            {
                "device_id": device_id,
                "room_id": ROOM_ID,
                "timestamp": timestamp,
                "light_level": light_level
            }
        )

    # Publish CO2 reading
    publish_reading(
        "classroom/co2",
        {
            "device_id": "environment01",
            "room_id": ROOM_ID,
            "timestamp": timestamp,
            "co2": co2
        }
    )


try:
    print("Starting Smart Classroom Simulator...")
    print(f"Publishing every {INTERVAL} seconds.")
    client.connect(BROKER, PORT, keepalive=60)
    client.loop_start()

    while True:
        simulate_classroom()
        time.sleep(INTERVAL)

except KeyboardInterrupt:
    print("\nSimulator stopped by user.")

except Exception as error:
    print(f"Simulator error: {error}")

finally:
    client.loop_stop()
    client.disconnect()
