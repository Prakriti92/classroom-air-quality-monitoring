
/*
  Smart Classroom - ESP32 Node
  Hardware:
    DHT11 -> GPIO 21
    Built-in LED -> GPIO 2

  Libraries:
    PubSubClient
    ArduinoJson 7
    DHT sensor library
    Adafruit Unified Sensor

  MQTT:
    Publish:
      classroom/temperature
      classroom/humidity
      classroom/esp32/led/state
      classroom/esp32/status

    Subscribe:
      classroom/esp32/led/cmd

  Sensor interval: 30 seconds
*/

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include "secrets.h"

// ---------- DEVICE CONFIGURATION ----------

#define DHT_PIN 21
#define DHT_TYPE DHT11
#define LED_PIN 2
#define LED_ON_LEVEL HIGH
#define LED_OFF_LEVEL LOW

const char* DEVICE_ID = "environment01";
const char* ROOM_ID = "room101";

const char* TEMP_TOPIC = "classroom/temperature";
const char* HUM_TOPIC = "classroom/humidity";
const char* LED_CMD_TOPIC = "classroom/esp32/led/cmd";
const char* LED_STATE_TOPIC = "classroom/esp32/led/state";
const char* STATUS_TOPIC = "classroom/esp32/status";

const unsigned long PUBLISH_INTERVAL = 30000;

// ---------- OBJECTS ----------

DHT dht(DHT_PIN, DHT_TYPE);

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

unsigned long lastPublish = 0;
bool ledState = false;

// ---------- LED STATE ----------

void reportLedState() {
  if (mqtt.connected()) {
    mqtt.publish(
      LED_STATE_TOPIC,
      ledState ? "ON" : "OFF",
      true
    );
  }
}

// ---------- MQTT MESSAGE CALLBACK ----------

void onMessage(char* topic, byte* payload, unsigned int length) {

  if (String(topic) != LED_CMD_TOPIC) {
    return;
  }

  String message;

  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  String command;

  JsonDocument doc;

  DeserializationError error = deserializeJson(doc, message);

  if (!error && doc["state"].is<const char*>()) {
    command = doc["state"].as<String>();
  } else {
    command = message;
  }

  command.trim();
  command.toUpperCase();

  if (command == "ON") {

  ledState = true;
  digitalWrite(LED_PIN, LED_ON_LEVEL);
  reportLedState();

  Serial.println("LED turned ON");

} else if (command == "OFF") {

  ledState = false;
  digitalWrite(LED_PIN, LED_OFF_LEVEL);
  reportLedState();

  Serial.println("LED turned OFF");

} else {

    Serial.println("Invalid LED command");
  }
}

// ---------- WIFI CONNECTION ----------

void connectWiFi() {

  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected!");

  Serial.print("ESP32 IP: ");
  Serial.println(WiFi.localIP());
}

// ---------- MQTT CONNECTION ----------

void connectMQTT() {

  while (!mqtt.connected()) {

    Serial.print("Connecting to MQTT...");

    bool connected = mqtt.connect(
      DEVICE_ID,
      nullptr,
      nullptr,
      STATUS_TOPIC,
      1,
      true,
      "offline"
    );

    if (connected) {

      Serial.println("MQTT connected!");

      mqtt.publish(STATUS_TOPIC, "online", true);

      mqtt.subscribe(LED_CMD_TOPIC, 1);

      reportLedState();

    } else {

      Serial.print("MQTT connection failed. State: ");
      Serial.println(mqtt.state());

      delay(3000);
    }
  }
}

// ---------- SENSOR DATA PUBLISH ----------

void publishReadings() {

  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {

    Serial.println("DHT11 reading failed!");
    return;
  }

  // DHT11 provides whole-number readings
  int t = (int)(temperature + 0.5);
  int h = (int)(humidity + 0.5);

  // Temperature JSON
  JsonDocument tempDoc;

  tempDoc["device_id"] = DEVICE_ID;
  tempDoc["room_id"] = ROOM_ID;
  tempDoc["temperature"] = t;

  char tempPayload[128];

  serializeJson(tempDoc, tempPayload, sizeof(tempPayload));

  // Humidity JSON
  JsonDocument humDoc;

  humDoc["device_id"] = DEVICE_ID;
  humDoc["room_id"] = ROOM_ID;
  humDoc["humidity"] = h;

  char humPayload[128];

  serializeJson(humDoc, humPayload, sizeof(humPayload));

  // Publish MQTT messages
  bool tempSent = mqtt.publish(TEMP_TOPIC, tempPayload);
  bool humSent = mqtt.publish(HUM_TOPIC, humPayload);

  Serial.println("-------------------------");

  Serial.print("Temperature: ");
  Serial.print(t);
  Serial.println(" C");

  Serial.print("Humidity: ");
  Serial.print(h);
  Serial.println(" %");

  Serial.print("Temperature published: ");
  Serial.println(tempSent ? "YES" : "NO");

  Serial.print("Humidity published: ");
  Serial.println(humSent ? "YES" : "NO");

  Serial.println("-------------------------");
}

// ---------- SETUP ----------

void setup() {

  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LED_OFF_LEVEL);

  dht.begin();

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
  mqtt.setBufferSize(256);

  connectWiFi();
  connectMQTT();

  // First reading immediately
  lastPublish = millis() - PUBLISH_INTERVAL;
}

// ---------- MAIN LOOP ----------

void loop() {

  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  if (!mqtt.connected()) {
    connectMQTT();
  }

  mqtt.loop();

  if (millis() - lastPublish >= PUBLISH_INTERVAL) {

    lastPublish = millis();

    publishReadings();
  }
}
