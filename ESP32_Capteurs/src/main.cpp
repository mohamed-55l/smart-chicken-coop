// Sensor node: same program for the Wokwi simulation and the real board.
// The MQTT topics and JSON keys are used by the Python gateway, Firebase,
// ThingsBoard and Angular: do not rename them.
#include <PubSubClient.h>
#include <WiFi.h>
#include <Wire.h>
#include "config.h"
#include "oled.h"
#include "water.h"

// WiFi: the simulator has its own network, the real board uses secrets.h
#ifdef WOKWI
#define WIFI_SSID "Wokwi-GUEST"
#define WIFI_PASSWORD ""
#else
#include "secrets.h"
#endif

// ================ MQTT ================
#define PREFIX "poulailler-k7x92/"
const char* TOPIC_TEMP = PREFIX "capteurs/temperature";
const char* TOPIC_HUM = PREFIX "capteurs/humidite";
const char* TOPIC_LIGHT = PREFIX "capteurs/lumiere";
const char* TOPIC_WATER = PREFIX "capteurs/eau";
const char* TOPIC_ACK = PREFIX "capteurs/alerte";

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
DHT dht(PIN_DHT, DHT_TYPE);
CoopDisplay display;
bool oledOk = false;

// ================ TIMING ================
const unsigned long PUBLISH_INTERVAL = 2000;
const unsigned long RECONNECT_INTERVAL = 5000;
const unsigned long DEBOUNCE_DELAY = 50;

unsigned long lastPublish = 0;
unsigned long lastReconnect = 0;
unsigned long lastButtonChange = 0;
bool lastButtonState = HIGH;

// ================ CONNECTION ================
// WiFi reconnects in the background: the display keeps working offline.
void maintainConnection() {
  if (mqtt.connected()) {
    mqtt.loop();
    return;
  }
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastReconnect < RECONNECT_INTERVAL) return;
  lastReconnect = millis();

  String clientId = "Coop_Sensors_" + String((uint32_t)(ESP.getEfuseMac() >> 16), HEX);
  Serial.printf("WiFi OK (%s), connecting to MQTT... ", WiFi.localIP().toString().c_str());
  if (mqtt.connect(clientId.c_str())) Serial.println("connected");
  else Serial.printf("failed, code %d\n", mqtt.state());
}

void publishValue(const char* topic, const char* key, float value, int decimals) {
  char message[64];
  snprintf(message, sizeof(message), "{\"%s\":%.*f}", key, decimals, value);
  if (!mqtt.publish(topic, message)) Serial.printf("Publish failed: %s\n", topic);
}

// ================ BUTTON ================
void checkButton() {
  bool state = digitalRead(PIN_BUTTON);
  if (state == lastButtonState || millis() - lastButtonChange <= DEBOUNCE_DELAY) return;
  lastButtonChange = millis();
  lastButtonState = state;

  if (state == LOW) {
    bool sent = mqtt.connected() && mqtt.publish(TOPIC_ACK, "{\"alerte\":\"ACQUITTEE\"}");
    Serial.println(sent ? "Alarm acknowledged" : "Button pressed, but MQTT is offline");
  }
}

// ================ OLED ================
void drawScreen(bool dhtOk, float t, float h, int light, WaterReading water) {
  if (!oledOk) return;
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Poulailler ");
  display.print(mqtt.connected() ? "EN LIGNE" : "HORS LIGNE");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setCursor(0, 16);
  if (dhtOk) display.printf("Temp : %.1f C\nHum  : %.0f %%", t, h);
  else display.print("Erreur DHT");

  display.setCursor(0, 34);
  display.printf("Lum  : %d %%\n", light);
  if (water.ok) display.printf("Eau  : %d %%", water.percent);
  else display.print("Eau  : erreur");

  display.drawRect(0, 54, 128, 10, SSD1306_WHITE);
  display.fillRect(2, 56, 124 * water.percent / 100, 6, SSD1306_WHITE);
  display.show();
}

// ================ SETUP ================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  dht.begin();
  setupWater();
  Wire.begin(PIN_SDA, PIN_SCL);

  oledOk = display.start();
  if (oledOk) {
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
  } else {
    Serial.println("OLED not found: continuing without display");
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  mqtt.setServer("broker.hivemq.com", 1883);
  mqtt.setSocketTimeout(3);
}

// ================ LOOP ================
void loop() {
  maintainConnection();
  checkButton();

  if (millis() - lastPublish < PUBLISH_INTERVAL) return;
  lastPublish = millis();

  float h = dht.readHumidity();
  float t = dht.readTemperature();
  bool dhtOk = !isnan(h) && !isnan(t);
  int light = toPercent(readAnalogAverage(PIN_LDR), LDR_RAW_DARK, LDR_RAW_BRIGHT);
  WaterReading water = readWater();

  if (mqtt.connected()) {
    if (dhtOk) {
      publishValue(TOPIC_TEMP, "temperature", t, 1);
      publishValue(TOPIC_HUM, "humidite", h, 1);
    }
    publishValue(TOPIC_LIGHT, "lumiere", light, 0);
    if (water.ok) publishValue(TOPIC_WATER, "eau", water.percent, 0);
  }

  drawScreen(dhtOk, t, h, light, water);
  if (!dhtOk) Serial.println("DHT error");
  if (!water.ok) Serial.println("Water sensor error: no echo");
  Serial.printf("WiFi:%s MQTT:%s T:%.1f H:%.0f Light:%d Water:%d\n",
                WiFi.status() == WL_CONNECTED ? "ok" : "--", mqtt.connected() ? "ok" : "--",
                t, h, light, water.percent);
}
