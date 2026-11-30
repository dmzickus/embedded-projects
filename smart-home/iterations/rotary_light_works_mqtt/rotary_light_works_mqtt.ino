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
const char* command_topic = "home/lights/esp32/set";
const char* brightness_state_topic   = "home/lights/esp32/brightness/state";
const char* brightness_command_topic = "home/lights/esp32/brightness/set";

// ==== Pins (adjust to your wiring) ====
const int pinCLK = 14;   // Rotary encoder CLK
const int pinDT  = 27;   // Rotary encoder DT
const int pinSW  = 26;   // Rotary push button
const int ledPin = 2;    // Onboard LED (ESP32 usually GPIO 2)

// ==== Globals ====
WiFiClient espClient;
PubSubClient client(espClient);

int lastCLK = HIGH;
int brightness = 50;   // Start in middle (0–100)
bool lightOn = false;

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

  if (String(topic) == command_topic) {
    if (msg.equalsIgnoreCase("ON")) {
      lightOn = true;
      digitalWrite(ledPin, HIGH);
      client.publish(state_topic, "ON", true);
    } else if (msg.equalsIgnoreCase("OFF")) {
      lightOn = false;
      digitalWrite(ledPin, LOW);
      client.publish(state_topic, "OFF", true);
    }
  } else if (String(topic) == brightness_command_topic) {
    int val = msg.toInt();
    if (val >= 0 && val <= 100) {
      brightness = val;
      client.publish(brightness_state_topic, String(brightness).c_str(), true);
      Serial.print("Brightness set via MQTT: ");
      Serial.println(brightness);
    }
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect("ESP32Client", mqtt_user, mqtt_password)) {
      Serial.println("connected");
      client.subscribe(command_topic);
      client.subscribe(brightness_command_topic);

      // Publish retained state on reconnect
      client.publish(state_topic, lightOn ? "ON" : "OFF", true);
      client.publish(brightness_state_topic, String(brightness).c_str(), true);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 2s");
      delay(2000);
    }
  }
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
    if (digitalRead(pinDT) != currentCLK) {
      brightness -= 10;
    } else {
      brightness += 10;
    }
    if (brightness > 100) brightness = 100;
    if (brightness < 0)   brightness = 0;

    client.publish(brightness_state_topic, String(brightness).c_str(), true);
    Serial.print("Brightness updated by rotary: ");
    Serial.println(brightness);
  }
  lastCLK = currentCLK;

  // Push button
  if (digitalRead(pinSW) == LOW) {
    delay(50); // debounce
    if (digitalRead(pinSW) == LOW) {
      lightOn = !lightOn;
      digitalWrite(ledPin, lightOn ? HIGH : LOW);
      client.publish(state_topic, lightOn ? "ON" : "OFF", true);
      Serial.print("Button pressed -> Light ");
      Serial.println(lightOn ? "ON" : "OFF");
      while (digitalRead(pinSW) == LOW); // wait for release
    }
  }
}
