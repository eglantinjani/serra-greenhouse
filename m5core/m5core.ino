#include <M5Unified.h>
#include <WiFi.h>
#include <PubSubClient.h>

const char* ssid        = "YOUR_WIFI_SSID";
const char* password    = "YOUR_WIFI_PASSWORD";

const char* mqtt_server = "172.20.10.2";
const int   mqtt_port   = 1883;

const char* clientID       = "serra-soil";
const char* topic_data     = "soildata";
const char* topic_status   = "serra/soil/status";
const char* topic_peer     = "serra/display/status";

// soil sensor AO -> G36
const int SENSOR_PIN = 36;
int RAW_DRY = 3800;
int RAW_WET = 1500;

const unsigned long SEND_INTERVAL = 5000;

WiFiClient wifiClient;
PubSubClient client(wifiClient);

int moisture = 0, raw = 0;
bool hasData = false;
bool peerOnline = false;
unsigned long tSend = 0, tMqtt = 0, tWifi = 0;

void readSensor() {
  long sum = 0;
  for (int i = 0; i < 32; i++) { sum += analogRead(SENSOR_PIN); delay(2); }
  raw = sum / 32;
  moisture = constrain(map(raw, RAW_DRY, RAW_WET, 0, 100), 0, 100);
  hasData = true;
}

void drawMoisture() {
  M5.Display.fillRect(0, 30, 320, 50, BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(YELLOW, BLACK);
  M5.Display.setCursor(10, 35);
  if (hasData) {
    M5.Display.printf("Soil moisture: %d%%", moisture);
    M5.Display.setCursor(10, 58);
    M5.Display.setTextColor(DARKGREY, BLACK);
    M5.Display.printf("raw: %d   ", raw);
  } else {
    M5.Display.print("Soil moisture: --%");
  }
}

void statusLine(int y, const char* name, bool on) {
  M5.Display.fillRect(0, y, 320, 18, BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(on ? GREEN : RED, BLACK);
  M5.Display.setCursor(10, y);
  M5.Display.printf("%s: %s", name, on ? "ONLINE" : "OFFLINE");
}

void updateStatus() {
  static int wifiBefore = -1, mqttBefore = -1, peerBefore = -1;
  bool wifiOk = WiFi.status() == WL_CONNECTED;
  bool mqttOk = client.connected();
  bool peerOk = mqttOk && peerOnline;

  if (wifiOk != wifiBefore) {
    wifiBefore = wifiOk;
    M5.Display.fillRect(0, 100, 320, 18, BLACK);
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(WHITE, BLACK);
    M5.Display.setCursor(10, 100);
    M5.Display.print("Network: ");
    M5.Display.print(wifiOk ? WiFi.SSID() : String("none"));
    statusLine(130, "WiFi", wifiOk);
  }
  if (mqttOk != mqttBefore) { mqttBefore = mqttOk; statusLine(155, "MQTT", mqttOk); }
  if (peerOk != peerBefore) { peerBefore = peerOk; statusLine(180, "DISP", peerOk); }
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
  M5.begin(cfg);
  Serial.begin(115200);

  analogReadResolution(12);
  analogSetPinAttenuation(SENSOR_PIN, ADC_11db);

  M5.Display.fillScreen(BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(CYAN, BLACK);
  M5.Display.setCursor(10, 8);
  M5.Display.print("SERRA SOIL");
  drawMoisture();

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
    drawMoisture();
    Serial.printf("Moisture: %d%% (raw %d)\n", moisture, raw);
    if (client.connected()) {
      // dataset: high value = dry soil
      client.publish(topic_data, String(100 - moisture).c_str());
    }
  }

  updateStatus();
}