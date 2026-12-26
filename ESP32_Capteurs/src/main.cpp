#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ================ WIFI ================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ================ MQTT ================
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

// IMPORTANT : changez ce prefixe (identique dans les 3 projets)
#define PREFIX "poulailler-k7x92/"

const char* topic_temp = PREFIX "capteurs/temperature";
const char* topic_hum  = PREFIX "capteurs/humidite";
const char* topic_lum  = PREFIX "capteurs/lumiere";
const char* topic_eau  = PREFIX "capteurs/eau";
const char* topic_btn  = PREFIX "capteurs/alerte";

WiFiClient espClient;
PubSubClient client(espClient);

// ================ CAPTEURS ================
#define DHTPIN 4
#define DHTTYPE DHT22

DHT dht(DHTPIN, DHTTYPE);

const int ldrPin = 34;
const int waterPin = 35;
const int buttonPin = 25;

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================ VARIABLES ================
unsigned long lastPublish = 0;
unsigned long lastReconnect = 0;
unsigned long lastButtonChange = 0;

bool lastButtonState = HIGH;

const unsigned long publishInterval = 2000;
const unsigned long debounceDelay = 50;

// ================ WIFI ================
void setup_wifi() {
  Serial.print("Connexion WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connecte !");
  Serial.print("IP : ");
  Serial.println(WiFi.localIP());
}

// ================ MQTT (non bloquant) ================
void reconnect() {
  if (millis() - lastReconnect < 2000) return;
  lastReconnect = millis();

  Serial.print("Connexion HiveMQ...");

  String clientId = "Poulailler_Cap_" + String((uint32_t)ESP.getEfuseMac(), HEX);

  if (client.connect(clientId.c_str())) {
    Serial.println("Connecte !");
  } else {
    Serial.print("Echec MQTT, code : ");
    Serial.println(client.state());
  }
}

// ================ PUBLICATION JSON ================
void publishData(const char* topic, const char* key, float value, int decimals) {
  char message[100];
  snprintf(message, sizeof(message), "{\"%s\":%.*f}", key, decimals, value);

  if (client.publish(topic, message)) {
    Serial.print("Publie ");
    Serial.print(topic);
    Serial.print(" : ");
    Serial.println(message);
  } else {
    Serial.println("Erreur publication MQTT");
  }
}

// ================ BOUTON (appele a chaque loop) ================
void checkButton() {
  bool state = digitalRead(buttonPin);

  if (state != lastButtonState && millis() - lastButtonChange > debounceDelay) {
    lastButtonChange = millis();
    lastButtonState = state;

    if (state == LOW) {
      if (client.connected()) {
        client.publish(topic_btn, "{\"alerte\":\"ACQUITTEE\"}");
      }
      Serial.println("Alerte acquittee !");
    }
  }
}

// ================ SETUP ================
void setup() {
  Serial.begin(115200);

  pinMode(ldrPin, INPUT);
  pinMode(waterPin, INPUT);
  pinMode(buttonPin, INPUT_PULLUP);

  dht.begin();

  Wire.begin(21, 22);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Poulailler IoT");
  lcd.setCursor(0, 1);
  lcd.print("Initialisation");

  setup_wifi();

  client.setServer(mqtt_server, mqtt_port);
  client.setBufferSize(256);

  delay(1000);
  lcd.clear();
}

// ================ LOOP ================
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    setup_wifi();
  }

  if (!client.connected()) {
    reconnect();
  } else {
    client.loop();
  }

  checkButton();

  if (millis() - lastPublish < publishInterval) return;
  lastPublish = millis();

  // Lecture des capteurs
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  // Module LDR : la tension AO DIMINUE quand la lumiere augmente,
  // on inverse donc l'echelle pour avoir 100 % = plein jour.
  int lightPercent = constrain(map(analogRead(ldrPin), 4095, 0, 0, 100), 0, 100);
  int waterPercent = constrain(map(analogRead(waterPin), 0, 4095, 0, 100), 0, 100);

  bool dhtOk = !(isnan(humidity) || isnan(temperature));
  if (!dhtOk) {
    Serial.println("Erreur DHT22 !");
  }

  // Publication MQTT (lumiere et eau publiees meme si le DHT22 echoue)
  if (client.connected()) {
    if (dhtOk) {
      publishData(topic_temp, "temperature", temperature, 1);
      publishData(topic_hum, "humidite", humidity, 1);
    }
    publishData(topic_lum, "lumiere", lightPercent, 0);
    publishData(topic_eau, "eau", waterPercent, 0);
  }

  // Affichage LCD (16 caracteres max)
  char line1[17];
  char line2[17];

  if (dhtOk) {
    snprintf(line1, sizeof(line1), "T:%.1fC H:%.0f%%", temperature, humidity);
  } else {
    snprintf(line1, sizeof(line1), "Erreur DHT22");
  }
  snprintf(line2, sizeof(line2), "E:%d%% L:%d%%", waterPercent, lightPercent);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print(line2);

  Serial.println("----------------------");
  if (dhtOk) Serial.printf("Temp: %.1f C | Hum: %.1f %%\n", temperature, humidity);
  Serial.printf("Lum: %d %% | Eau: %d %%\n", lightPercent, waterPercent);
}