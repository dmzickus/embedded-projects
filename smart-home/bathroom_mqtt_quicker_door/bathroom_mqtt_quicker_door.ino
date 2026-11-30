#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "secrets.h"  // copy secrets.example.h -> secrets.h

// ==== WiFi + MQTT Credentials ====
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* mqtt_server = MQTT_HOST;   // HA/Mosquitto IP
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;
const char* mqtt_client_id = "bathroom-esp";

// ==== Topics ====
const char* door_state_topic = "home/sensors/bathroom/door/state";
const char* temp_state_topic = "home/sensors/bathroom/temp/state";
const char* humidity_state_topic = "home/sensors/bathroom/humidity/state";

// ==== Pins (adjust to your wiring) ====
#define DHTPIN 2 // Pin connected to DATA, D4
#define DHTTYPE DHT11 // Define sensor type
#define DOORPIN 0 // Pin connected to Reed Sensor, which is grounded; D3
const int ledPin = 2;

// ==== Globals ====
WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(DHTPIN, DHTTYPE);

unsigned long last_update = millis();
unsigned long wait_time = 2000;
bool door_open;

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
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect(mqtt_client_id, mqtt_user, mqtt_password)) {
      Serial.println("connected");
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
  pinMode(DOORPIN, INPUT_PULLUP);
  dht.begin();
  pinMode(ledPin, OUTPUT);
  door_open = digitalRead(DOORPIN);

  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

void postDHT() {
  float humidity = dht.readHumidity();
  float temperatureC = dht.readTemperature();
  float temperatureF = dht.readTemperature(true);
  if (isnan(humidity) || isnan(temperatureC) || isnan(temperatureF)) {
    Serial.println("Failed to read from DHT11 sensor!");
    return;
  }
  Serial.print("Humidity: ");
  Serial.print(humidity);
  Serial.print("% | Temperature: ");
  Serial.print(temperatureC);
  Serial.print("°C ~ ");
  Serial.print(temperatureF);
  Serial.println("°F");

  client.publish(temp_state_topic, String(temperatureF).c_str(), true);
  client.publish(humidity_state_topic, String(humidity).c_str(), true);
}

void updateDoor() {
  bool isOpen = digitalRead(DOORPIN);
  if (isOpen != door_open) {
    door_open = isOpen;
    const char* state = isOpen ? "open" : "closed";
    Serial.print("Door is ");
    Serial.println(state);
    client.publish(door_state_topic, state, true);
  }
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // wait 2 seconds
  if (millis() - last_update > wait_time) {
    postDHT();
    last_update = millis();
  }

  // let the cpu breathe
  delay(1);
  updateDoor();
}
