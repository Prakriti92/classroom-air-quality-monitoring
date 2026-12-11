
import json
import paho.mqtt.client as mqtt

message = {
    "device_id": "test-device",
    "room_id": "room101",
    "temperature": 25.5
}

client = mqtt.Client(
    mqtt.CallbackAPIVersion.VERSION2,
    client_id="mqtt-test-client"
)

try:
    client.connect("localhost", 1883, 60)
    client.loop_start()

    info = client.publish(
        "classroom/temperature",
        json.dumps(message),
        qos=1
    )

    info.wait_for_publish(timeout=5)

    print("Test message published successfully!")

finally:
    client.loop_stop()
    client.disconnect()
