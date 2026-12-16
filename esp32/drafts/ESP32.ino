// DHT11 module (pins -, +, S) on an ESP32 DevKit:  - -> GND,  + -> 3V3,  S -> D21 (GPIO21)
#include <DHT.h>
#include <WiFi.h>

const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";
#define DHTPIN 21
#define DHTTYPE DHT11
#define LED_PIN 2
DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  
  dht.begin();
  //Serial.println("\nDHT11 on GPIO21");
   Serial.print("Connecting to WiFi");
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
  Serial.println("Smart Classroom Monitoring System");
   while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected!");

  Serial.print("ESP32 IP Address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  delay(2000);                              // the DHT11 gives at most one reading per second
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h)) { Serial.println("read failed"); return; }
  Serial.printf("{\"celsius\":%.1f,\"humidity\":%.0f,\"heat_index\":%.1f,\"led\":\"ON\"}\n", t, h, dht.computeHeatIndex(t, h, false));
  digitalWrite(LED_PIN, HIGH);
  //Serial.println("LED ON");
  delay(1000);

  digitalWrite(LED_PIN, LOW);
  Serial.println("LED OFF");
  delay(1000);
}