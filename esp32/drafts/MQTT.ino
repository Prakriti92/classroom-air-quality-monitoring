#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// WiFi
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

// MQTT
const char* mqtt_server = "YOUR_BROKER_IP";
const int mqtt_port = 1883;
const char* topic = "classroom/sensors";

// Sensor and LED
#define DHTPIN 21
#define DHTTYPE DHT11
#define LED_PIN 2

DHT dht(DHTPIN, DHTTYPE);

WiFiClient espClient;
PubSubClient client(espClient);

void setup() {
  Serial.begin(115200);

  dht.begin();
  pinMode(LED_PIN, OUTPUT);

  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected!");
  Serial.println(WiFi.localIP());

  client.setServer(mqtt_server, mqtt_port);
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connecting to MQTT...");

    if (client.connect("ESP32_Classroom")) {
      Serial.println("Connected!");
    } else {
      Serial.print("Failed, state=");
      Serial.println(client.state());
      delay(2000);
    }
  }
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }

  client.loop();

  delay(2000);

  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    Serial.println("read failed");
    return;
  }

  float heatIndex = dht.computeHeatIndex(t, h, false);

  digitalWrite(LED_PIN, HIGH);

  char payload[150];

  snprintf(payload, sizeof(payload),
    "{\"celsius\":%.1f,\"humidity\":%.0f,\"heat_index\":%.1f,\"led\":\"ON\"}",
    t, h, heatIndex);

  Serial.println(payload);

  client.publish(topic, payload);

  delay(1000);

  digitalWrite(LED_PIN, LOW);

  Serial.println("LED OFF");

  client.publish(topic,
    "{\"led\":\"OFF\"}");
}
