#include <DHT.h>
#define DHT_PIN 21
#define LED_PIN 2
DHT dht(DHT_PIN, DHT11);
unsigned long last = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  dht.begin();
}

void loop() {
  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.trim(); s.toUpperCase();
    if (s == "ON") digitalWrite(LED_PIN, HIGH);
    else if (s == "OFF") digitalWrite(LED_PIN, LOW);
  }
  if (last == 0 || millis() - last >= 10000) {
    last = millis();
    float t = dht.readTemperature(), h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      Serial.print("{\"t\":"); Serial.print((int)(t + 0.5));
      Serial.print(",\"h\":"); Serial.print((int)(h + 0.5));
      Serial.println("}");
    }
  }
}