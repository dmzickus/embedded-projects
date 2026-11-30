#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include "secrets.h"  // copy secrets.example.h -> secrets.h

// ==== WiFi + MQTT Credentials ====
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* mqtt_server = MQTT_HOST;   // HA/Mosquitto IP
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;
const char* mqtt_id = "ESP_LR";

// ==== OTA ====
const char* ota_hostname = "living-room-led";
const char* ota_password = OTA_PASS;   // set before flashing; the IDE asks for it on each upload

// ==== Optional static IP (set true once you've picked a free address) ====
const bool USE_STATIC_IP = false;
IPAddress local_IP(192, 168, 1, 60);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress dns(192, 168, 1, 1);

// ==== Topics ====
const char* state_topic   = "home/lights/living_room/led/state";
const char* command_topic = "home/lights/living_room/led/command";
const char* brightness_state_topic   = "home/lights/living_room/led/brightness/state";
const char* brightness_command_topic = "home/lights/living_room/led/brightness/command";
const char* rgb_state_topic = "home/lights/living_room/led/rgb/state";
const char* rgb_command_topic = "home/lights/living_room/led/rgb/command";
const char* availability_topic = "home/lights/living_room/led/availability";

// ==== Pins (adjust to your wiring) ====
const int rPin = 15; // D7
const int gPin = 13; // D8
const int bPin = 12; // D6
const int ledPin = 2;    // Onboard LED (ESP32 usually GPIO 2)

// ==== Globals ====
WiFiClient espClient;
PubSubClient client(espClient);

int brightness = 255;   // 0–255, same scale HA sends
bool lightOn = true;
int rVal = 255;
int gVal = 255;
int bVal = 255;
String rgb = "255,255,255";

void setup_wifi() {
  delay(10);
  Serial.println("Connecting to WiFi...");
  WiFi.mode(WIFI_STA);
  if (USE_STATIC_IP) WiFi.config(local_IP, gateway, subnet, dns);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("WiFi connected. IP: ");
  Serial.println(WiFi.localIP());
}

void ledWrite(int pin, int val) {
  if (pin == gPin || pin == bPin) val /= 4; // Mute these colors so red looks equal (smh my head)
  int newVal = val * ((float) brightness / 255.0);
  // Invert the value because we are working with the circuit backwards current
  newVal = 255 - newVal;
  analogWrite(pin, newVal);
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
      ledWrite(rPin, rVal);
      ledWrite(gPin, gVal);
      ledWrite(bPin, bVal);
      client.publish(state_topic, "ON", true);
      Serial.println("LED turned ON via MQTT");
    } else if (msg.equalsIgnoreCase("OFF")) {
      lightOn = false;
      ledWrite(rPin, LOW);
      ledWrite(gPin, LOW);
      ledWrite(bPin, LOW);
      client.publish(state_topic, "OFF", true);
      Serial.println("LED turned OFF via MQTT");
    }
  } else if (String(topic) == brightness_command_topic) {
    int val = msg.toInt();
    if (val >= 0 && val <= 255) {
      brightness = val;
      if (lightOn) {
        ledWrite(rPin, rVal);
        ledWrite(gPin, gVal);
        ledWrite(bPin, bVal);
      }
      client.publish(brightness_state_topic, String(brightness).c_str(), true);
      Serial.print("Brightness set via MQTT: ");
      Serial.println(brightness);
    }
  } else if (String(topic) == rgb_command_topic) {
    int r = msg.substring(0, msg.indexOf(",")).toInt();
    int g = msg.substring(msg.indexOf(",") + 1, msg.lastIndexOf(",")).toInt();
    int b = msg.substring(msg.lastIndexOf(",") + 1).toInt();
    if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
      rVal = r;
      gVal = g;
      bVal = b;
      rgb = msg;
      ledWrite(rPin, rVal);
      ledWrite(gPin, gVal);
      ledWrite(bPin, bVal);
      client.publish(rgb_state_topic, msg.c_str(), true);
      Serial.print("RGB set via MQTT: ");
      Serial.println(msg);
    }
  }
}

void reconnect() {
  if (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect(mqtt_id, mqtt_user, mqtt_password, availability_topic, 0, true, "offline")) {
      client.publish(availability_topic, "online", true);
      Serial.println("connected");
      client.subscribe(command_topic);
      client.subscribe(brightness_command_topic);
      client.subscribe(rgb_command_topic);

      // Publish retained state on reconnect
      client.publish(state_topic, lightOn ? "ON" : "OFF", true);
      client.publish(brightness_state_topic, String(brightness).c_str(), true);
      client.publish(rgb_state_topic, rgb.c_str(), true);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retrying in 2s");
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(rPin, INPUT_PULLUP);
  pinMode(gPin, INPUT_PULLUP);
  pinMode(bPin, INPUT_PULLUP);
  pinMode(ledPin, OUTPUT);

  ledWrite(rPin, rVal);
  ledWrite(gPin, gVal);
  ledWrite(bPin, bVal);

  setup_wifi();
  ArduinoOTA.setHostname(ota_hostname);
  ArduinoOTA.setPassword(ota_password);
  ArduinoOTA.onStart([]() { Serial.println("OTA update starting"); });
  ArduinoOTA.onEnd([]() { Serial.println("\nOTA update done, rebooting"); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("OTA error %u\n", e); });
  ArduinoOTA.begin();

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    setup_wifi();
  }
  ArduinoOTA.handle();
  static unsigned long lastAttempt = 0;
  if (!client.connected() && millis() - lastAttempt > 2000) {
    lastAttempt = millis();
    reconnect();
  }
  client.loop();
}
