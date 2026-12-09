#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <NewPing.h>

// Config Jaringan WiFi
const char* ssid = "IPhone";
const char* password = "qazxsw12345";

// Config MQTT Broker
const char* mqttServer   = "broker.hivemq.com"; // Disamakan dengan dashboard web
const int   mqttPort     = 1883;
const char* clientId     = "1208011";
const char* mqttId       = "NodeMCU-1208011";
const char* mqttUsername = "";
const char* mqttPassword = "";

// Buffer untuk menyusun nama topic dinamis
char topicBuffer[64];

// Config Sensor HC-SR04
#define TRIGGER_PIN  D4 
#define ECHO_PIN     D3  
#define MAX_DISTANCE 100 
NewPing sensorJarakHcsr04(TRIGGER_PIN, ECHO_PIN, MAX_DISTANCE); 
unsigned int distance;

// Config Buzzer
#define BUZZER_PIN D2

WiFiClient espClient;
PubSubClient client(espClient);

// Helper function untuk menggabungkan clientId + subtopic
const char* buildTopic(const char* subTopic) {
  snprintf(topicBuffer, sizeof(topicBuffer), "%s/%s", clientId, subTopic);
  return topicBuffer;
}

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  
  for (int i = 0; i <= 5; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(200);
    digitalWrite(BUZZER_PIN, LOW);
    delay(200);
  }
  digitalWrite(BUZZER_PIN, HIGH);
  
  connectToWifi();
  connectToMqttCloud();
}

void loop() {
  client.loop();
  if (!client.connected()) {
    Serial.println("Koneksi MQTT terputus, silahkan reconnect");
    connectToMqttCloud();
  } else {
    sendMqttNodeMcuActive();
    sendMqttSensorHcsr04(); 
  }
}

void connectToWifi() {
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
      Serial.print("Gagal terhubung ke MQTT Broker ");
      delay(5000);
    }
  }
}

void sendMqttSensorHcsr04() {
  client.publish(buildTopic("status_koneksi_sensor"), "1"); 
  distance = sensorJarakHcsr04.ping_cm();  
  Serial.print("Jarak: ");
  Serial.println(distance);
  
  char str_distance[8];
  sprintf(str_distance, "%d", distance); 
  client.publish(buildTopic("nilai_sensor"), str_distance);
  delay(2000); 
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
      digitalWrite(BUZZER_PIN, LOW);
    } else if (messagePayload == "false") {
      Serial.println("Buzzer OFF");
      digitalWrite(BUZZER_PIN, HIGH);
    }
  } else if (strcmp(topic, buildTopic("device_nodemcu")) == 0) {
    if (messagePayload == "restart") {
      Serial.println("NodeMCU Restart");
      ESP.restart();
    }
  }
}

void sendMqttNodeMcuActive() {
  client.publish(buildTopic("status_koneksi_nodemcu"), "1"); 
}