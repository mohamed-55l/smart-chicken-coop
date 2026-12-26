#include <WiFi.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>

// ================ WIFI ================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ================ MQTT ================
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

// IMPORTANT : changez ce prefixe (identique dans les 3 projets)
#define PREFIX "poulailler-k7x92/"

const char* topic_cmd_porte  = PREFIX "commandes/porte";
const char* topic_cmd_ventilo = PREFIX "commandes/ventilo";
const char* topic_cmd_led    = PREFIX "commandes/led";
const char* topic_cmd_buzzer = PREFIX "commandes/buzzer";

WiFiClient espClient;
PubSubClient client(espClient);

// ================ ACTIONNEURS ================
const int servoPin = 18;
const int buzzerPin = 23;
const int ledRedPin = 15;
const int ledGreenPin = 2;
const int ledBluePin = 4;
// Ventilateur : moteur pas a pas bipolaire pilote par un driver A4988
const int stepPin = 5;
const int dirPin = 19;
const unsigned long STEP_HALF_PERIOD_US = 1500;  // ~100 tr/min (200 pas/tour)

bool ventiloOn = false;
bool stepLevel = false;
unsigned long lastStepToggle = 0;
unsigned long lastReconnect = 0;

const int BUZZER_CH = 4;  // canal LEDC (core 2.x), evite le conflit avec le servo

Servo porteServo;

// ================ BUZZER ================
void buzzerOn() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(buzzerPin, 2000);
#else
  ledcWriteTone(BUZZER_CH, 2000);
#endif
}

void buzzerOff() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(buzzerPin, 0);
#else
  ledcWriteTone(BUZZER_CH, 0);
#endif
}

// ================ LED RGB ================
void setRGBColor(bool r, bool g, bool b) {
  digitalWrite(ledRedPin, r ? HIGH : LOW);
  digitalWrite(ledGreenPin, g ? HIGH : LOW);
  digitalWrite(ledBluePin, b ? HIGH : LOW);
}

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
}

// ================ CALLBACK MQTT ================
void callback(char* topic, byte* payload, unsigned int length) {
  char message[30];

  if (length == 0 || length >= sizeof(message)) {
    return;
  }

  memcpy(message, payload, length);
  message[length] = '\0';

  Serial.println("-------------------------");
  Serial.print("Commande recue [");
  Serial.print(topic);
  Serial.print("] : ");
  Serial.println(message);

  if (strcmp(topic, topic_cmd_porte) == 0) {
    if (strcmp(message, "OPEN") == 0) {
      porteServo.write(90);
      Serial.println("Porte ouverte - 90 degres");
    } else if (strcmp(message, "CLOSE") == 0) {
      porteServo.write(0);
      Serial.println("Porte fermee - 0 degres");
    }
  }
  else if (strcmp(topic, topic_cmd_ventilo) == 0) {
    if (strcmp(message, "ON") == 0) {
      ventiloOn = true;
      Serial.println("Ventilateur ON");
    } else if (strcmp(message, "OFF") == 0) {
      ventiloOn = false;
      Serial.println("Ventilateur OFF");
    }
  }
  else if (strcmp(topic, topic_cmd_led) == 0) {
    if (strcmp(message, "VERT") == 0) {
      setRGBColor(false, true, false);
      Serial.println("LED VERTE");
    } else if (strcmp(message, "ORANGE") == 0) {
      setRGBColor(true, true, false);
      Serial.println("LED ORANGE");
    } else if (strcmp(message, "ROUGE") == 0) {
      setRGBColor(true, false, false);
      Serial.println("LED ROUGE");
    } else if (strcmp(message, "OFF") == 0) {
      setRGBColor(false, false, false);
      Serial.println("LED OFF");
    }
  }
  else if (strcmp(topic, topic_cmd_buzzer) == 0) {
    if (strcmp(message, "ON") == 0) {
      buzzerOn();
      Serial.println("BUZZER ON");
    } else if (strcmp(message, "OFF") == 0) {
      buzzerOff();
      Serial.println("BUZZER OFF");
    }
  }
}

// ================ RECONNEXION MQTT (non bloquant) ================
// Non bloquant pour que le moteur du ventilateur continue de tourner.
void reconnect() {
  if (millis() - lastReconnect < 2000) return;
  lastReconnect = millis();

  Serial.print("Connexion HiveMQ Actionneurs...");

  String clientId = "Poulailler_Act_" + String((uint32_t)ESP.getEfuseMac(), HEX);

  if (client.connect(clientId.c_str())) {
    Serial.println("Connecte !");

    client.subscribe(topic_cmd_porte);
    client.subscribe(topic_cmd_ventilo);
    client.subscribe(topic_cmd_led);
    client.subscribe(topic_cmd_buzzer);

    Serial.println("Abonne aux quatre topics.");
  } else {
    Serial.print("Echec MQTT : ");
    Serial.println(client.state());
  }
}

// ================ VENTILATEUR (pas a pas) ================
void updateVentilo() {
  if (!ventiloOn) return;

  unsigned long now = micros();
  if (now - lastStepToggle >= STEP_HALF_PERIOD_US) {
    lastStepToggle = now;
    stepLevel = !stepLevel;
    digitalWrite(stepPin, stepLevel ? HIGH : LOW);
  }
}

// ================ SETUP ================
void setup() {
  Serial.begin(115200);

  // Sorties
  pinMode(ledRedPin, OUTPUT);
  pinMode(ledGreenPin, OUTPUT);
  pinMode(ledBluePin, OUTPUT);
  pinMode(stepPin, OUTPUT);
  pinMode(dirPin, OUTPUT);
  digitalWrite(dirPin, HIGH);
  digitalWrite(stepPin, LOW);

  // Buzzer (LEDC)
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(buzzerPin, 2000, 8);
#else
  ledcSetup(BUZZER_CH, 2000, 8);
  ledcAttachPin(buzzerPin, BUZZER_CH);
#endif
  buzzerOff();

  // Servo
  ESP32PWM::allocateTimer(0);
  porteServo.setPeriodHertz(50);
  porteServo.attach(servoPin, 500, 2400);
  porteServo.write(0);

  // Etat initial
  setRGBColor(false, true, false);
  ventiloOn = false;

  setup_wifi();

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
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

  updateVentilo();
}