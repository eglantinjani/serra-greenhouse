#include <M5Unified.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "M5UnitENV.h"

const char* ssid        = "YOUR_WIFI_SSID";
const char* password    = "YOUR_WIFI_PASSWORD";

const char* mqtt_server = "172.20.10.2";
const int   mqtt_port   = 1883;

const char* clientID     = "serra-air";
const char* topic_data   = "airdata";
const char* topic_status = "serra/air/status";
const char* topic_peer   = "serra/display/status";

// ENV III: SDA -> G0, SCL -> G26
const int HAT_SDA = 0;
const int HAT_SCL = 26;

const unsigned long SEND_INTERVAL = 5000;

SHT3X sensor;
WiFiClient wifiClient;
PubSubClient client(wifiClient);

float temp = 0, hum = 0;
bool hasData = false;
bool sensorOk = false;
bool peerOnline = false;
unsigned long tSend = 0, tMqtt = 0, tWifi = 0;

void readSensor() {
  sensorOk = sensor.update();
  if (!sensorOk) return;
  temp = sensor.cTemp;
  hum  = sensor.humidity;
  hasData = true;
}

void drawValues() {
  M5.Display.fillRect(0, 22, 240, 40, BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(YELLOW, BLACK);
  M5.Display.setCursor(4, 24);
  if (hasData) M5.Display.printf("Temp: %.1f C", temp);
  else         M5.Display.print("Temp: --.- C");
  M5.Display.setCursor(4, 44);
  if (hasData) M5.Display.printf("Hum:  %.0f %%", hum);
  else         M5.Display.print("Hum:  -- %");
}

void statusLine(int y, const char* name, bool on) {
  M5.Display.fillRect(0, y, 240, 18, BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(on ? GREEN : RED, BLACK);
  M5.Display.setCursor(4, y);
  M5.Display.printf("%s: %s", name, on ? "ONLINE" : "OFFLINE");
}

void updateStatus() {
  static int wifiBefore = -1, mqttBefore = -1, peerBefore = -1;
  bool wifiOk = WiFi.status() == WL_CONNECTED;
  bool mqttOk = client.connected();
  bool peerOk = mqttOk && peerOnline;

  if (wifiOk != wifiBefore) { wifiBefore = wifiOk; statusLine(70, "WiFi", wifiOk); }
  if (mqttOk != mqttBefore) { mqttBefore = mqttOk; statusLine(90, "MQTT", mqttOk); }
  if (peerOk != peerBefore) { peerBefore = peerOk; statusLine(110, "DISP", peerOk); }
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  if (String(topic) == topic_peer) peerOnline = (msg == "online");
}

void handleNetwork() {
  if (WiFi.status() != WL_CONNECTED) {
    peerOnline = false;
    if (millis() - tWifi > 10000) {
      tWifi = millis();
      WiFi.disconnect();
      WiFi.begin(ssid, password);
    }
    return;
  }
  if (!client.connected()) {
    peerOnline = false;
    if (millis() - tMqtt > 3000) {
      tMqtt = millis();
      // last will
      if (client.connect(clientID, topic_status, 1, true, "offline")) {
        client.publish(topic_status, "online", true);
        client.subscribe(topic_peer);
      }
    }
  }
  client.loop();
}

void setup() {
  auto cfg = M5.config();
  cfg.internal_mic = false;
  M5.begin(cfg);
  Serial.begin(115200);

  sensorOk = sensor.begin(&Wire, SHT3X_I2C_ADDR, HAT_SDA, HAT_SCL, 400000U);
  Serial.println(sensorOk ? "ENV III found" : "ENV III NOT found");

  M5.Display.setRotation(1);
  M5.Display.fillScreen(BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(CYAN, BLACK);
  M5.Display.setCursor(4, 2);
  M5.Display.print("SERRA AIR");
  drawValues();

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  tWifi = millis();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
  client.setKeepAlive(5);
  client.setSocketTimeout(2);
}

void loop() {
  M5.update();
  handleNetwork();

  if (millis() - tSend >= SEND_INTERVAL || M5.BtnA.wasPressed()) {
    tSend = millis();
    readSensor();
    drawValues();
    Serial.printf("Temp: %.1f C  Hum: %.0f %%\n", temp, hum);
    if (client.connected() && sensorOk) {
      String payload = String(temp, 1) + "," + String((int)round(hum));
      client.publish(topic_data, payload.c_str());
    }
  }

  updateStatus();
}