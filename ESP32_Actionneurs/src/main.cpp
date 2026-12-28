// Actuator node: same program for the Wokwi simulation and the real board.
// The MQTT topics and commands are sent by the Python gateway: do not
// rename them.
#include <PubSubClient.h>
#include <WiFi.h>
#include "actuators.h"
#include "voice_alerts.h"

// WiFi: the simulator has its own network, the real board uses secrets.h
#ifdef WOKWI
#define WIFI_SSID "Wokwi-GUEST"
#define WIFI_PASSWORD ""
#else
#include "secrets.h"
#endif

// ================ MQTT ================
#define PREFIX "poulailler-k7x92/"
const char* TOPIC_DOOR = PREFIX "commandes/porte";
const char* TOPIC_FAN = PREFIX "commandes/ventilo";
const char* TOPIC_LED = PREFIX "commandes/led";
const char* TOPIC_BUZZER = PREFIX "commandes/buzzer";
// Sensor values, only used to choose the voice messages.
const char* TOPIC_TEMP = PREFIX "capteurs/temperature";
const char* TOPIC_HUM = PREFIX "capteurs/humidite";
const char* TOPIC_WATER = PREFIX "capteurs/eau";
const char* TOPIC_ACK = PREFIX "capteurs/alerte";

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

const unsigned long RECONNECT_INTERVAL = 5000;
unsigned long lastReconnect = 0;

// ================ COMMANDS ================
// Reads the number in {"key":12.3}. Returns false if there is none.
bool readValue(const char* json, float& value) {
  const char* colon = strchr(json, ':');
  if (!colon) return false;
  char* end;
  value = strtof(colon + 1, &end);
  return end != colon + 1 && isfinite(value);
}

void onMessage(char* topic, byte* payload, unsigned int length) {
  char message[64];
  if (length == 0 || length >= sizeof(message)) return;
  memcpy(message, payload, length);
  message[length] = '\0';
  Serial.printf("Message [%s] : %s\n", topic, message);

  auto topicIs = [&](const char* t) { return strcmp(topic, t) == 0; };
  auto messageIs = [&](const char* m) { return strcmp(message, m) == 0; };

  if (topicIs(TOPIC_DOOR)) {
    if (messageIs("OPEN")) moveDoor(true);
    else if (messageIs("CLOSE")) moveDoor(false);
  } else if (topicIs(TOPIC_FAN)) {
    if (messageIs("ON")) setFan(true);
    else if (messageIs("OFF")) setFan(false);
  } else if (topicIs(TOPIC_LED)) {
    if (messageIs("VERT")) setLed(0, 255, 0);
    else if (messageIs("ORANGE")) setLed(255, 80, 0);
    else if (messageIs("ROUGE")) setLed(255, 0, 0);
    else if (messageIs("OFF")) setLed(0, 0, 0);
  } else if (topicIs(TOPIC_BUZZER)) {
    if (messageIs("ON")) setBuzzer(true);
    else if (messageIs("OFF")) setBuzzer(false);
  } else if (topicIs(TOPIC_ACK)) {
    if (strstr(message, "ACQUITTEE")) onAcknowledged();
  } else {
    float value;
    if (!readValue(message, value)) return;
    if (topicIs(TOPIC_TEMP)) onTemperature(value);
    else if (topicIs(TOPIC_HUM)) onHumidity(value);
    else if (topicIs(TOPIC_WATER)) onWater(value);
  }
}

// ================ CONNECTION ================
void maintainConnection() {
  if (mqtt.connected()) {
    mqtt.loop();
    return;
  }
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastReconnect < RECONNECT_INTERVAL) return;
  lastReconnect = millis();

  String clientId = "Coop_Actuators_" + String((uint32_t)(ESP.getEfuseMac() >> 16), HEX);
  Serial.printf("WiFi OK (%s), connecting to MQTT... ", WiFi.localIP().toString().c_str());
  if (mqtt.connect(clientId.c_str())) {
    Serial.println("connected");
    mqtt.subscribe(TOPIC_DOOR);
    mqtt.subscribe(TOPIC_FAN);
    mqtt.subscribe(TOPIC_LED);
    mqtt.subscribe(TOPIC_BUZZER);
    mqtt.subscribe(TOPIC_TEMP);
    mqtt.subscribe(TOPIC_HUM);
    mqtt.subscribe(TOPIC_WATER);
    mqtt.subscribe(TOPIC_ACK);
    static bool welcomed = false;
    if (!welcomed) say(VOICE_WELCOME);
    welcomed = true;
  } else {
    Serial.printf("failed, code %d\n", mqtt.state());
  }
}

void setup() {
  Serial.begin(115200);
  setupActuators();
  setupVoice();
  setLed(0, 0, 255);  // blue: waiting for the first command

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  mqtt.setServer("broker.hivemq.com", 1883);
  mqtt.setSocketTimeout(3);
  mqtt.setCallback(onMessage);
}

void loop() {
  maintainConnection();
  updateDoor();
  updateVoice();
}
