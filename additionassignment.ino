// ESP32 + DHT11 -> Mosquitto
// Libraries: ArduinoMqttClient, DHT sensor library, Adafruit Unified Sensor
#include <WiFi.h>
#include <ArduinoMqttClient.h>
#include <DHT.h>

const char* WIFI_SSID     = "myUUM_Guest";  // 2.4 GHz network only
const char* WIFI_PASSWORD = "";             // open network

const char* MQTT_BROKER = "10.19.15.83";
const int   MQTT_PORT   = 1884;
const char* MQTT_USER   = "aqil03";
const char* MQTT_PASS   = "kiritokun 26";

const char* TEMP_TOPIC    = "students/aqil03/temperature";
const char* HUM_TOPIC     = "students/aqil03/humidity";
const char* DATA_TOPIC    = "students/aqil03/data";
const char* STATUS_TOPIC  = "students/aqil03/status";
const char* COMMAND_TOPIC = "students/aqil03/commands";

DHT dht(4, DHT11);  // DATA on GPIO 4
WiFiClient network;
MqttClient mqttClient(network);
unsigned long lastPublish = 0, lastMqttAttempt = 0, lastWifiAttempt = 0;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  unsigned long startedAt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startedAt < 20000) {
    delay(500);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("\nESP32 IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWi-Fi connection timed out.");
  }
}

void publishMessage(const char* topic, const String& payload, bool retain = false) {
  mqttClient.beginMessage(topic, retain);
  mqttClient.print(payload);
  mqttClient.endMessage();
}

void connectMqtt() {
  lastMqttAttempt = millis();
  Serial.println("Connecting to Mosquitto...");
  mqttClient.setId("esp32-aqil03");
  mqttClient.setUsernamePassword(MQTT_USER, MQTT_PASS);

  // Last Will: broker publishes "offline" if the ESP32 disappears
  mqttClient.beginWill(STATUS_TOPIC, true, 1);
  mqttClient.print("offline");
  mqttClient.endWill();

  if (!mqttClient.connect(MQTT_BROKER, MQTT_PORT)) {
    Serial.print("MQTT connection error: ");
    Serial.println(mqttClient.connectError());
    return;
  }
  publishMessage(STATUS_TOPIC, "online", true);
  mqttClient.subscribe(COMMAND_TOPIC);
  Serial.println("MQTT connected");
}

void publishReading() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (isnan(h) || isnan(t)) {
    Serial.println("DHT11 read failed. Check wiring.");
    return;
  }
  String temp = String(t, 1), hum = String(h, 1);
  String json = "{\"temperature\":" + temp + ",\"humidity\":" + hum + "}";
  publishMessage(TEMP_TOPIC, temp);
  publishMessage(HUM_TOPIC, hum);
  publishMessage(DATA_TOPIC, json);
  Serial.println("Published: " + json);
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  connectWiFi();
  if (WiFi.status() == WL_CONNECTED) connectMqtt();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastWifiAttempt > 10000) {
      lastWifiAttempt = millis();
      Serial.println("Wi-Fi disconnected; reconnecting...");
      WiFi.reconnect();
    }
    delay(10);
    return;
  }

  if (!mqttClient.connected()) {
    if (millis() - lastMqttAttempt > 5000) connectMqtt();
    return;
  }

  if (mqttClient.parseMessage()) {  // also keeps the connection alive
    Serial.print("Command: ");
    while (mqttClient.available()) Serial.print((char)mqttClient.read());
    Serial.println();
  }

  if (millis() - lastPublish >= 3000) {
    lastPublish = millis();
    publishReading();
  }
}