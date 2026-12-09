#include <WiFi.h>
#include <PubSubClient.h>

// Config Jaringan WiFi
const char* ssid = "IPhone";
const char* password = "qazxsw12345";

// Config MQTT Broker
const char* mqttServer   = "broker.hivemq.com"; // Disamakan dengan dashboard web
const int   mqttPort     = 1883;
const char* clientId     = "1208011";
const char* mqttId       = "ESP32-1208011";
const char* mqttUsername = "";
const char* mqttPassword = "";

// Buffer untuk menyusun nama topic dinamis
char topicBuffer[64];

// Config Sensor HC-SR04 (Pin GPIO ESP32)
#define TRIGGER_PIN  18
#define ECHO_PIN     19
#define MAX_DISTANCE 100
unsigned int distance = 0;

// Config Buzzer Active Module (Low Level Trigger: LOW = ON, HIGH = OFF)
#define BUZZER_PIN   23

// Timer non-blocking untuk pengiriman data sensor (2 detik)
unsigned long lastSendTime = 0;
const unsigned long sendInterval = 2000;

WiFiClient espClient;
PubSubClient client(espClient);

// Helper function untuk menggabungkan clientId + subtopic
const char* buildTopic(const char* subTopic) {
  snprintf(topicBuffer, sizeof(topicBuffer), "%s/%s", clientId, subTopic);
  return topicBuffer;
}

// Fungsi baca jarak HC-SR04 dalam cm (tanpa library NewPing agar aman di semua versi ESP32 Core)
unsigned int readDistanceCm() {
  digitalWrite(TRIGGER_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIGGER_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIGGER_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 20000); // Timeout ~20ms
  if (duration == 0) {
    return 0;
  }

  unsigned int cm = (unsigned int)(duration * 0.034 / 2.0);
  if (cm > MAX_DISTANCE) {
    return 0;
  }
  return cm;
}

void setup() {
  Serial.begin(115200);

  // Setup pin HC-SR04
  pinMode(TRIGGER_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIGGER_PIN, LOW);

  // Setup pin Buzzer (Low Level Trigger: set HIGH dulu agar tidak bunyi saat boot)
  digitalWrite(BUZZER_PIN, HIGH);
  pinMode(BUZZER_PIN, OUTPUT);

  // Bunyi beep inisialisasi
  for (int i = 0; i <= 5; i++) {
    digitalWrite(BUZZER_PIN, LOW);  // Buzzer ON
    delay(200);
    digitalWrite(BUZZER_PIN, HIGH); // Buzzer OFF
    delay(200);
  }
  digitalWrite(BUZZER_PIN, HIGH);   // Pastikan Buzzer OFF

  connectToWifi();
  connectToMqttCloud();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWifi();
  }

  if (!client.connected()) {
    Serial.println("Koneksi MQTT terputus, mencoba reconnect...");
    connectToMqttCloud();
  }

  client.loop();

  unsigned long now = millis();
  if (now - lastSendTime >= sendInterval) {
    lastSendTime = now;
    sendMqttNodeMcuActive();
    sendMqttSensorHcsr04();
  }
}

void connectToWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("Mencoba membuat koneksi ke Router WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void connectToMqttCloud() {
  client.setServer(mqttServer, mqttPort);
  client.setCallback(receiveMessage);
  while (!client.connected()) {
    Serial.println("Mencoba koneksi ke MQTT Broker...");
    if (client.connect(mqttId, mqttUsername, mqttPassword)) {
      Serial.println("Berhasil terhubung ke MQTT Broker");

      // Subscribe menggunakan clientId dinamis
      client.subscribe(buildTopic("status_buzzer"));
      client.subscribe(buildTopic("device_nodemcu"));
    } else {
      Serial.print("Gagal terhubung ke MQTT Broker, rc=");
      Serial.println(client.state());
      delay(5000);
    }
  }
}

void sendMqttSensorHcsr04() {
  client.publish(buildTopic("status_koneksi_sensor"), "1");
  distance = readDistanceCm();
  Serial.print("Jarak: ");
  Serial.print(distance);
  Serial.println(" cm");

  char str_distance[8];
  sprintf(str_distance, "%u", distance);
  client.publish(buildTopic("nilai_sensor"), str_distance);
}

void receiveMessage(char *topic, byte *payload, unsigned int length) {
  String messagePayload;
  for (unsigned int i = 0; i < length; i++) {
    messagePayload += (char)payload[i];
  }
  Serial.print("Message arrived in topic: ");
  Serial.println(topic);
  Serial.print("Message: ");
  Serial.println(messagePayload);
  Serial.println("-----------------------");

  // Bandingkan topic masuk dengan clientId dinamis
  if (strcmp(topic, buildTopic("status_buzzer")) == 0) {
    if (messagePayload == "true") {
      Serial.println("Buzzer ON");
      digitalWrite(BUZZER_PIN, LOW);  // Low Level Trigger -> ON
    } else if (messagePayload == "false") {
      Serial.println("Buzzer OFF");
      digitalWrite(BUZZER_PIN, HIGH); // Low Level Trigger -> OFF
    }
  } else if (strcmp(topic, buildTopic("device_nodemcu")) == 0) {
    if (messagePayload == "restart") {
      Serial.println("ESP32 Restart");
      ESP.restart();
    }
  }
}

void sendMqttNodeMcuActive() {
  client.publish(buildTopic("status_koneksi_nodemcu"), "1");
}
