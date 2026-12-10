#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include "secrets.h"
#include "SensorHAL.h"

WiFiClientSecure net;
PubSubClient client(net);
unsigned long lastPublishMs = 0;
const unsigned long PUBLISH_INTERVAL_MS = 5000;

void syncTimeNTP() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  time_t now = time(nullptr);
  while (now < 1700000000) {
    delay(500);
    now = time(nullptr);
  }
}

void connectAWS() {
  net.setCACert(AWS_CERT_CA);
  net.setCertificate(AWS_CERT_CRT);
  net.setPrivateKey(AWS_CERT_PRIVATE);
  client.setServer(AWS_IOT_ENDPOINT, 8883);

  while (!client.connected()) {
    // LWT publishes offline status automatically if node drops
    if (client.connect(THING_NAME, nullptr, nullptr, MQTT_TOPIC_STATUS, 1, true, "{\"status\":\"offline\"}")) {
      client.publish(MQTT_TOPIC_STATUS, "{\"status\":\"online\"}", true);
    } else {
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  hal_init();

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) delay(500);

  syncTimeNTP();
  connectAWS();
}

void loop() {
  if (!client.connected()) connectAWS();
  client.loop();

  if (millis() - lastPublishMs >= PUBLISH_INTERVAL_MS) {
    lastPublishMs = millis();
    GateSensorReading r = hal_read();

    StaticJsonDocument<384> doc;
    doc["gate_id"] = "gate_n1";
    doc["cluster"] = "N";
    doc["timestamp"] = (long)time(nullptr);
    doc["queue_length_cm"] = r.queue_length_cm;
    doc["queue_people_est"] = max(0, (int)round(r.queue_length_cm / 25.0)); // ~25cm near-field proxy; cloud refines via conservation
    doc["people_passed_last_min"] = r.people_passed_last_min;
    doc["turnstile_status"] = r.turnstile_status;
    doc["screening_status"] = r.screening_status;
    doc["battery_voltage"] = 4.2;
    doc["rssi"] = WiFi.RSSI();
    doc["firmware_version"] = "0.1.0-hal";

    char payload[384];
    serializeJson(doc, payload);
    client.publish(MQTT_TOPIC_TELEMETRY, payload);
    Serial.println(payload);
  }
}