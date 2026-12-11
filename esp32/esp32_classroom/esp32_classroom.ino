/*
  Smart Classroom - ESP32 node (DHT22 + LED)
  Libraries (Arduino Library Manager): PubSubClient, ArduinoJson (v7), "DHT sensor library" + "Adafruit Unified Sensor"
  Board: "ESP32 Dev Module"

  Wiring:  DHT22 data -> GPIO 4 (10k pull-up to 3V3 if your module has none)   LED -> GPIO 26 -> 220 ohm -> LED -> GND

  Publishes every 30 s:   classroom/temperature   {"device_id":"esp32-01","room_id":"room101","temperature":22.4}
                          classroom/humidity      {"device_id":"esp32-01","room_id":"room101","humidity":48.1}
  Subscribes:             classroom/esp32/led/cmd {"state":"ON"|"OFF", ...}   (plain text ON/OFF also accepted)
  Reports:                classroom/esp32/led/state  "ON"/"OFF" (retained)  - acknowledgement of the command
                          classroom/esp32/status     "online" / "offline" (retained, offline = MQTT last will)
*/
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>

// ---- EDIT THESE ----
const char* WIFI_SSID = "YOUR_WIFI";
const char* WIFI_PASS = "YOUR_PASSWORD";
const char* MQTT_HOST = "192.168.1.50";   // IP of the Raspberry Pi (or your PC while testing)
const uint16_t MQTT_PORT = 1883;
// --------------------
const char* DEVICE_ID = "esp32-01";
const char* ROOM_ID = "room101";
const int DHT_PIN = 4, LED_PIN = 26;
const unsigned long PUBLISH_MS = 30000;

DHT dht(DHT_PIN, DHT22);
WiFiClient wifi;
PubSubClient mqtt(wifi);
unsigned long lastPublish = 0;

void reportLed(bool on) { mqtt.publish("classroom/esp32/led/state", on ? "ON" : "OFF", true); }

void onMessage(char* topic, byte* payload, unsigned int len) {
  String body; for (unsigned int i = 0; i < len; i++) body += (char)payload[i];
  String state;
  JsonDocument doc;
  if (deserializeJson(doc, body) == DeserializationError::Ok && doc["state"].is<const char*>()) state = doc["state"].as<String>();
  else state = body;                       // fallback: plain "ON" / "OFF"
  state.trim(); state.toUpperCase();
  if (state == "ON" || state == "OFF") {
    digitalWrite(LED_PIN, state == "ON" ? HIGH : LOW);
    reportLed(state == "ON");
    Serial.printf("LED %s (cmd: %s)\n", state.c_str(), body.c_str());
  }
}

void connectWifi() {
  WiFi.mode(WIFI_STA); WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println(WiFi.localIP());
}

void connectMqtt() {
  while (!mqtt.connected()) {
    Serial.print("MQTT...");
    // client id, no user/pass, last-will topic, qos 1, retained, last-will message
    if (mqtt.connect(DEVICE_ID, nullptr, nullptr, "classroom/esp32/status", 1, true, "offline")) {
      mqtt.publish("classroom/esp32/status", "online", true);
      mqtt.subscribe("classroom/esp32/led/cmd", 1);     // retained command is delivered right after (re)connect
      Serial.println("connected");
    } else { Serial.printf("failed rc=%d, retry in 3 s\n", mqtt.state()); delay(3000); }
  }
}

void publishReadings() {
  float t = dht.readTemperature(), h = dht.readHumidity();
  if (isnan(t) || isnan(h)) { Serial.println("DHT22 read failed - skipping this cycle"); return; }
  char buf[128];
  snprintf(buf, sizeof buf, "{\"device_id\":\"%s\",\"room_id\":\"%s\",\"temperature\":%.1f}", DEVICE_ID, ROOM_ID, t);
  mqtt.publish("classroom/temperature", buf);
  snprintf(buf, sizeof buf, "{\"device_id\":\"%s\",\"room_id\":\"%s\",\"humidity\":%.1f}", DEVICE_ID, ROOM_ID, h);
  mqtt.publish("classroom/humidity", buf);
  Serial.printf("T=%.1f  H=%.1f\n", t, h);
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT); digitalWrite(LED_PIN, LOW);
  dht.begin();
  connectWifi();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWifi();
  if (!mqtt.connected()) connectMqtt();
  mqtt.loop();
  if (millis() - lastPublish >= PUBLISH_MS) { lastPublish = millis(); publishReadings(); }
}
