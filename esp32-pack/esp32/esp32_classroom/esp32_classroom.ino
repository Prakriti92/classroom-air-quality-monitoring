/*
  Smart Classroom - ESP32 node (real device: DHT11 temperature/humidity sensor + LED)

  Publishes  classroom/temperature          {"device_id","room_id","timestamp","temperature"}
             classroom/humidity             {"device_id","room_id","timestamp","humidity"}
             classroom/esp32/led/state      "ON" / "OFF"   (retained)
             classroom/esp32/status         "online" / "offline" (retained, offline = Last Will)
  Subscribes classroom/esp32/led/cmd        {"state":"ON",...}  or plain  ON / OFF   (sent by Node-RED)

  Libraries (Arduino IDE > Library Manager):
    - PubSubClient            (Nick O'Leary)
    - DHT sensor library      (Adafruit)  + "Adafruit Unified Sensor" when asked
  Board: "ESP32 Dev Module"
  Copy secrets.h.example to secrets.h and edit it before uploading.
*/
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <time.h>
#include <string.h>
#include <strings.h>
#include "secrets.h"

// ---------------- hardware ----------------
#define DHT_PIN   4          // DHT11 DATA pin
#define DHT_TYPE  DHT11      // DHT11 (whole numbers). Use DHT22 only if you really have a DHT22.
#define LED_PIN   26         // LED anode (long leg) through a 220 ohm resistor, cathode to GND

// ---------------- project constants ----------------
static const char* DEVICE_ID = "environment01";
static const char* ROOM_ID   = "room101";
static const char* T_TEMP    = "classroom/temperature";
static const char* T_HUM     = "classroom/humidity";
static const char* T_CMD     = "classroom/esp32/led/cmd";
static const char* T_STATE   = "classroom/esp32/led/state";
static const char* T_STATUS  = "classroom/esp32/status";
static const unsigned long PUBLISH_EVERY_MS = 30000;   // same rhythm as the simulator (30 s)

DHT dht(DHT_PIN, DHT_TYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

bool ledOn = false;
unsigned long lastPublish = 0;

// ---------------- helpers ----------------
// Returns 1 for ON, 0 for OFF, -1 if the payload is not understood.
// Accepts  {"state":"ON","reason":"..."}  or plain  ON / OFF / 1 / 0.
int parseLedState(const char* p, unsigned int n) {
  char buf[256];
  if (n >= sizeof(buf)) n = sizeof(buf) - 1;
  memcpy(buf, p, n);
  buf[n] = 0;
  const char* v = buf;
  const char* k = strstr(buf, "\"state\"");
  if (k) {                                   // JSON: read the value after "state":
    const char* c = strchr(k, ':');
    if (!c) return -1;
    const char* q = strchr(c, '"');
    if (!q) return -1;
    v = q + 1;
  }
  while (*v == ' ' || *v == '"' || *v == '\r' || *v == '\n') v++;
  if (strncasecmp(v, "ON", 2) == 0 || *v == '1') return 1;
  if (strncasecmp(v, "OFF", 3) == 0 || *v == '0') return 0;
  return -1;
}

void setLed(bool on) {
  ledOn = on;
  digitalWrite(LED_PIN, on ? HIGH : LOW);
  mqtt.publish(T_STATE, on ? "ON" : "OFF", true);   // retained
  Serial.printf("LED -> %s\n", on ? "ON" : "OFF");
}

void onMessage(char* topic, byte* payload, unsigned int length) {
  Serial.printf("MQTT in  %s : %.*s\n", topic, length, (const char*)payload);
  if (strcmp(topic, T_CMD) != 0) return;
  int s = parseLedState((const char*)payload, length);
  if (s >= 0) setLed(s == 1);
}

// UTC time as ISO-8601, or empty string if the clock is not synchronised yet.
bool isoNow(char* out, size_t n) {
  struct tm tm;
  if (!getLocalTime(&tm, 0)) return false;
  strftime(out, n, "%Y-%m-%dT%H:%M:%SZ", &tm);
  return true;
}

void connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.printf("Wi-Fi: connecting to %s ", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { delay(500); Serial.print("."); }
  if (WiFi.status() == WL_CONNECTED) Serial.printf("\nWi-Fi OK, IP %s\n", WiFi.localIP().toString().c_str());
  else Serial.println("\nWi-Fi failed (will retry)");
}

void connectMqtt() {
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED) return;
  Serial.printf("MQTT: connecting to %s:%d ... ", MQTT_HOST, MQTT_PORT);
  // clientId, user, pass, willTopic, willQos, willRetain, willMessage
  if (mqtt.connect("esp32-classroom-env01", nullptr, nullptr, T_STATUS, 1, true, "offline")) {
    Serial.println("connected");
    mqtt.publish(T_STATUS, "online", true);
    mqtt.subscribe(T_CMD, 1);                 // the broker re-sends the last retained command
    mqtt.publish(T_STATE, ledOn ? "ON" : "OFF", true);
  } else {
    Serial.printf("failed, rc=%d (retry in 5 s)\n", mqtt.state());
  }
}

void publishReading(const char* topic, const char* field, float value) {
  char ts[32];
  char msg[200];
  if (isoNow(ts, sizeof(ts))) {
    snprintf(msg, sizeof(msg),
             "{\"device_id\":\"%s\",\"room_id\":\"%s\",\"timestamp\":\"%s\",\"%s\":%.1f}",
             DEVICE_ID, ROOM_ID, ts, field, value);
  } else {                                    // clock not ready: Node-RED/InfluxDB use arrival time
    snprintf(msg, sizeof(msg),
             "{\"device_id\":\"%s\",\"room_id\":\"%s\",\"%s\":%.1f}",
             DEVICE_ID, ROOM_ID, field, value);
  }
  bool ok = mqtt.publish(topic, msg);
  Serial.printf("MQTT out %s %s (%s)\n", topic, msg, ok ? "ok" : "FAILED");
}

// ---------------- Arduino entry points ----------------
void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  dht.begin();
  connectWifi();
  configTime(0, 0, "pool.ntp.org", "time.google.com");   // UTC clock for the timestamps
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(512);
  mqtt.setCallback(onMessage);
}

void loop() {
  connectWifi();
  static unsigned long lastTry = 0;
  if (!mqtt.connected() && millis() - lastTry > 5000) { lastTry = millis(); connectMqtt(); }
  mqtt.loop();

  if (mqtt.connected() && millis() - lastPublish >= PUBLISH_EVERY_MS) {
    lastPublish = millis();
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    if (isnan(t) || isnan(h)) {
      Serial.println("DHT read failed: check the wiring (DATA pin, 3.3 V, GND)");
    } else {
      publishReading(T_TEMP, "temperature", t);
      publishReading(T_HUM,  "humidity",    h);
    }
  }
}
