#include <WiFi.h>
#include <PubSubClient.h>
#include "secrets.h"  // copy secrets.example.h -> secrets.h

// ----------------------
// WiFi & MQTT Settings
// ----------------------
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;

const char* mqtt_server = MQTT_HOST;
const int   mqtt_port     = 1883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;

// MQTT Topics
const char* state_topic   = "home/lights/esp32/state"; // ESP -> HA
const char* command_topic = "home/lights/esp32/set";   // HA -> ESP

// ----------------------
// Hardware
// ----------------------
const int ledPin = 2;  // Onboard LED (GPIO 2), 0 for esp8266
bool ledState = false;

// ----------------------
// Clients
// ----------------------
WiFiClient espClient;
PubSubClient client(espClient);

// ----------------------
// WiFi Connect
// ----------------------
void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

// ----------------------
// Publish Helper
// ----------------------
void publishState() {
  client.publish(state_topic, ledState ? "ON" : "OFF", true);
}

// ----------------------
// MQTT Callback
// ----------------------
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

  if (String(topic) == command_topic) {
    if (msg.equalsIgnoreCase("ON")) {
      ledState = true;
      digitalWrite(ledPin, HIGH);
      Serial.println("LED ON");
    } else if (msg.equalsIgnoreCase("OFF")) {
      ledState = false;
      digitalWrite(ledPin, LOW);
      Serial.println("LED OFF");
    }
    publishState();
  }
}

// ----------------------
// MQTT Reconnect
// ----------------------
void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect("fridge-esp", mqtt_user, mqtt_password)) {
      Serial.println("connected");
      client.subscribe(command_topic);
      publishState();  // publish initial state
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      delay(5000);
    }
  }
}

// ----------------------
// Setup
// ----------------------
void setup() {
  Serial.begin(115200);
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);

  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
}

// ----------------------
// Main Loop
// ----------------------
void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();
}
