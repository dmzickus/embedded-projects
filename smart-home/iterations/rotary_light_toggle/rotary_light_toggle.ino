#include <WiFi.h>
#include <PubSubClient.h>
#include "secrets.h"  // copy secrets.example.h -> secrets.h

// ==== WiFi + MQTT Credentials ====
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* mqtt_server = MQTT_HOST;   // HA/Mosquitto IP
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;

// ==== Topics ====
const char* state_topic   = "home/lights/esp32/state";
const char* brightness_state_topic   = "home/lights/esp32/brightness/state";

// ==== Pins (adjust to your wiring) ====
const int pinCLK = 14;   // Rotary encoder CLK
const int pinDT  = 27;   // Rotary encoder DT
const int pinSW  = 26;   // Rotary push button
const int ledPin = 2;    // Onboard LED (ESP32 usually GPIO 2)

// ==== Globals ====
WiFiClient espClient;
PubSubClient client(espClient);

int lastCLK = HIGH;

void setup_wifi() {
  delay(10);
  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("WiFi connected. IP: ");
  Serial.println(WiFi.localIP());
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();

  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(msg);
}

void reconnect() {
  digitalWrite(ledPin, LOW);
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect("ESP32Client", mqtt_user, mqtt_password)) {
      Serial.println("connected");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 2s");
      delay(2000);
    }
  }
  digitalWrite(ledPin, HIGH);
}

void setup() {
  Serial.begin(115200);
  pinMode(pinCLK, INPUT_PULLUP);
  pinMode(pinDT, INPUT_PULLUP);
  pinMode(pinSW, INPUT_PULLUP);
  pinMode(ledPin, OUTPUT);

  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // Rotary encoder
  int currentCLK = digitalRead(pinCLK);
  if (currentCLK != lastCLK && currentCLK == LOW) {
    Serial.print("Brightness updated by rotary: ");
    if (digitalRead(pinDT) != currentCLK) {
      Serial.println("decrease");
      client.publish(brightness_state_topic, "decrease", true);
    } else {
      Serial.println("increase");
      client.publish(brightness_state_topic, "increase", true);
    }
  }
  lastCLK = currentCLK;

  // Push button
  if (digitalRead(pinSW) == LOW) {
    delay(50); // debounce
    if (digitalRead(pinSW) == LOW) {
      int count = 20;
      while (digitalRead(pinSW) == LOW && count > 0) { // press and hold
        delay(50);
        count--;
      }
      
      Serial.print("Button pressed -> Light ");
      if (count > 0) {
        client.publish(state_topic, "toggle", true);
        Serial.println("toggle");
      } else {
        client.publish(state_topic, "reset", true);
        Serial.println("reset");
      }
      while(digitalRead(pinSW) == LOW); // wait for release
    }
  }
}
