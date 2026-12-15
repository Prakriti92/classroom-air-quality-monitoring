# Smart Classroom: Intelligent Classroom Monitoring and Energy Saving

Master IoT 1 - IoT Data Streams 2026 - **Path A (low-rate data)**
Group: Prakriti and Artemis Moradi Kakavand

A small IoT system that watches one classroom (room 101): temperature, humidity, motion and ambient light.
It switches the light on or off by itself, warns when the room is too warm, and warns when the air is too dry or too humid.

> **Server:** Docker Compose on a laptop (agreed with the professor instead of a Raspberry Pi, on <date>).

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
| Temperature and humidity sensor (DHT11) | 1 | **Real**, on the ESP32 (simulated when no ESP32 is connected) | temperature and humidity every 30 s |
| Motion sensor | 4 | Simulated | occupied / empty |
| Ambient light sensor | 5 | Simulated | light level |
| LED (actuator) | 1 | **Real**, on the ESP32 | turned on/off by Node-RED |

That is 4 kinds and 11 devices.
