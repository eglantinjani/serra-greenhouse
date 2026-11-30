#include <M5Unified.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

const char* ssid        = "YOUR_WIFI_SSID";
const char* password    = "YOUR_WIFI_PASSWORD";

const char* mqtt_server = "172.20.10.2";
const int   mqtt_port   = 1883;

const char* clientID     = "serra-display";
const char* topic_air    = "airdata";
const char* topic_soil   = "soildata";
const char* topic_status = "serra/display/status";
const char* topic_ctrl   = "greenhouse/control";

// L9110 fan: INA -> G26, INB -> G5 (PWM)
const int FAN_INA = 26;
const int FAN_INB = 5;
const unsigned long CMD_TIMEOUT = 60000;

WiFiClient wifiClient;
PubSubClient client(wifiClient);

float temp = 0, hum = 0;
int moist = 0;
bool hasAir = false, hasSoil = false;
bool fanOn = false, pumpOn = false;
int fanDuty = 0;
bool hasCmd = false;
unsigned long tCmd = 0;
bool redraw = true;
unsigned long tMqtt = 0, tWifi = 0;

int fanSpeed(float t) {
  if (t < 22) return 140;
  if (t < 25) return 180;
  if (t < 27) return 220;
  return 255;
}

void setFan(bool on) {
  digitalWrite(FAN_INA, LOW);
  fanDuty = on ? fanSpeed(temp) : 0;
  analogWrite(FAN_INB, fanDuty);
}

void applyFan(bool on) {
  if (on != fanOn) Serial.printf("Fan %s\n", on ? "ON" : "OFF");
  fanOn = on;
  setFan(fanOn);
  redraw = true;
}

bool readState(JsonVariant v, bool &out) {
  if (v.isNull()) return false;
  if (v.is<bool>()) { out = v.as<bool>(); return true; }
  if (v.is<const char*>()) {
    String t = v.as<const char*>(); t.toLowerCase();
    out = (t == "on" || t == "1" || t == "true");
    return true;
  }
  out = v.as<float>() != 0;
  return true;
}

void drawValues() {
  M5.Display.fillRect(0, 30, 320, 125, BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(YELLOW, BLACK);
  M5.Display.setCursor(10, 35);
  if (hasAir) M5.Display.printf("Temp:  %.1f C", temp); else M5.Display.print("Temp:  --.- C");
  M5.Display.setCursor(10, 58);
  if (hasAir) M5.Display.printf("Hum:   %.0f %%", hum);  else M5.Display.print("Hum:   -- %");
  M5.Display.setCursor(10, 81);
  if (hasSoil) M5.Display.printf("Moist: %d %%", moist); else M5.Display.print("Moist: -- %");
  M5.Display.setCursor(10, 104);
  M5.Display.setTextColor(fanOn ? GREEN : DARKGREY, BLACK);
  if (fanOn) M5.Display.printf("Fan:   ON %d%%  ", fanDuty * 100 / 255);
  else       M5.Display.print("Fan:   OFF      ");
  M5.Display.setCursor(10, 127);
  M5.Display.setTextColor(pumpOn ? GREEN : DARKGREY, BLACK);
  M5.Display.printf("Pump:  %s ", pumpOn ? "ON" : "OFF");
}

void statusLine(int y, const char* name, bool on) {
  M5.Display.fillRect(0, y, 320, 18, BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(on ? GREEN : RED, BLACK);
  M5.Display.setCursor(10, y);
  M5.Display.printf("%s: %s", name, on ? "ONLINE" : "OFFLINE");
}

void updateStatus() {
  static int wifiBefore = -1, mqttBefore = -1;
  bool wifiOk = WiFi.status() == WL_CONNECTED;
  bool mqttOk = client.connected();
  if (wifiOk != wifiBefore) { wifiBefore = wifiOk; statusLine(160, "WiFi", wifiOk); }
  if (mqttOk != mqttBefore) { mqttBefore = mqttOk; statusLine(185, "MQTT", mqttOk); }
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  if (strcmp(topic, topic_air) == 0) {
    int comma = msg.indexOf(',');
    if (comma < 0) return;
    temp = msg.substring(0, comma).toFloat();
    hum  = msg.substring(comma + 1).toFloat();
    hasAir = true;
    if (fanOn) setFan(true);
  } else if (strcmp(topic, topic_soil) == 0) {
    moist = 100 - msg.toInt();
    hasSoil = true;
  } else if (strcmp(topic, topic_ctrl) == 0) {
    StaticJsonDocument<128> doc;
    if (deserializeJson(doc, msg)) { Serial.println("Bad command: " + msg); return; }
    bool fan, pump;
    if (!readState(doc["fan"], fan) && !readState(doc["fan_state"], fan)) {
      Serial.println("Command without fan: " + msg); return;
    }
    if (readState(doc["pump"], pump) || readState(doc["pump_state"], pump)) pumpOn = pump;
    hasCmd = true;
    tCmd = millis();
    applyFan(fan);
  }
  redraw = true;
}

void handleNetwork() {
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - tWifi > 10000) {
      tWifi = millis();
      WiFi.disconnect();
      WiFi.begin(ssid, password);
    }
    return;
  }
  if (!client.connected()) {
    if (millis() - tMqtt > 3000) {
      tMqtt = millis();
      // last will
      if (client.connect(clientID, topic_status, 1, true, "offline")) {
        client.publish(topic_status, "online", true);
        client.subscribe(topic_air);
        client.subscribe(topic_soil);
        client.subscribe(topic_ctrl);
      }
    }
  }
  client.loop();
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Power.setExtOutput(true);
  Serial.begin(115200);

  pinMode(FAN_INA, OUTPUT);
  pinMode(FAN_INB, OUTPUT);
  setFan(false);

  M5.Display.fillScreen(BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(CYAN, BLACK);
  M5.Display.setCursor(10, 8);
  M5.Display.print("SERRA DISPLAY");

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

  if (M5.BtnB.wasPressed()) {
    fanOn = !fanOn;
    setFan(fanOn);
    redraw = true;
  }

  // no command for 60 s -> all OFF
  if (hasCmd && millis() - tCmd > CMD_TIMEOUT) {
    hasCmd = false;
    pumpOn = false;
    applyFan(false);
    Serial.println("Command expired, fan OFF");
  }

  if (redraw) { redraw = false; drawValues(); }
  updateStatus();
}