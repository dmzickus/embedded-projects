#include <WiFi.h>
#include <PubSubClient.h>
#include "secrets.h"  // copy secrets.example.h -> secrets.h
// ==== Extra Libraries ====

// ==== End Extra Libraries ====


// ==== WiFi + MQTT Credentials ====
// DON'T TOUCH ME!!!
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* mqtt_server = MQTT_HOST;   // HA/Mosquitto IP
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;

// ==== Topics ====
// EDIT ME!!!!
// *******************************************************************************************************
// Think of topics as file paths for posting data
// All topics will be in the 'home' directory
// Then followed by the type of device, like 'light' or 'switch'
// The name of the device
  // Be careful that it is unique from other running topics
// Optional:
  // If the device has many such sensors / entities
  // Add a path for each sensor
// And finally, a 'set' topic for setting the state
  // This is also optional, as some sensors are read only
// And a 'state' topic for posting the state of the device
  // This is mandatory
// Also by convention one is named state_topic and the other is command_topic
  // Add the name to them so they are more descriptive though
/*Examples
const char* state_topic   = "home/lights/esp32/state";
const char* command_topic = "home/lights/esp32/set";
const char* brightness_state_topic   = "home/lights/esp32/brightness/state";
const char* brightness_command_topic = "home/lights/esp32/brightness/set";
End Examples */
const char* command_topic = "home/lights/living_room/led/command";
const char* brightness_command_topic = "home/lights/living_room/led/brightness/command";
const char* rgb_command_topic = "home/lights/living_room/led/rgb/command";


// ==== End Topics ====

// ==== Pins (adjust to your wiring) ====
// EDIT ME!!!!
// *******************************************************************************************************
/* Examples
const int pinCLK = 14;   // Rotary encoder CLK
const int pinDT  = 27;   // Rotary encoder DT
const int pinSW  = 26;   // Rotary push button
const int ledPin = 2;    // Onboard LED (ESP32 usually GPIO 2)
End Examples */
const int r = 15;
const int g = 12;
const int b = 13;

// ==== End Pins ====

// ==== Globals ====
// EDIT ME!!!!
// *******************************************************************************************************
// DON'T TOUCH ME!!!
WiFiClient espClient;
PubSubClient client(espClient);

/* Examples
int lastCLK = HIGH;
int currentCLK;
int brightness = 50;   // Start in middle (0–100)
bool lightOn = false;
End Examples */


// ==== End Globals ====

// DON'T TOUCH ME!!!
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

// DON'T TOUCH ME!!!
void publish(char* topic, char* value) {
  client.publish(topic, value, true);
}

// DON'T TOUCH ME!!!
void publish(char* topic, String value) {
  // If you have a non-String value
  // Wrap it in String(value)
  // To use this function
  client.publish(topic, value.c_str(), true);
}

/* Example function for listenForNewMessages
void doSomething(String msg) {
  I can take the msg as a parameter if I want to
  I can leave it as a String
  Or convert it to an int
    int val = msg.toInt();
  I can set a pin to a new state
    digitalWrite(ledPin, HIGH);
  I can update global variables
    lightOn = true;
  I can check for conditions
  And call other functions
  I can even print updates to the serial terminal
    Serial.print("Brightness updated via MQTT: ");
    Serial.println(String(brightness));
  But always remember to send a confirmation message back!
    publish(state_topic, "ON");
}
End Example */ 

// EDIT ME!!!!
// *******************************************************************************************************
void listenForNewMessages(char* topic, String msg) { 
  // Helper functions:
  // DON'T TOUCH ME!!!
  bool newMessageOn = [](char* checkTopic) {
    return String(topic) == checkTopic;
  };

  bool messageIs = [](String message) {
    return msg.equalsIgnoreCase(message);
  };
  // End helper functions

  /*
  if (newMessageOn(topic1)) {
    if (messageIs("ON")) {
      doSomething();
    } else if (messageIs("OFF")) {
      doSomethingElse();
    }
  } else if (newMessageOn(topic2)) {
    doAnotherThing(msg);
  }
  */
  // Add your own message checks below:
  // EDIT ME!!!!
  // *******************************************************************************************************

}

// DON'T TOUCH ME!!!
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

  listenForNewMessages(topic, msg);
}

// EDIT ME!!!!
// *******************************************************************************************************
void subscriptions() {
  // This is where you subscribe to all of your topics to listen to
  /* Examples
  client.subscribe(command_topic);
  client.subscribe(brightness_command_topic);
  End Ex*/
}

// DON'T TOUCH ME!!!
void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect("ESP32Client", mqtt_user, mqtt_password)) {
      Serial.println("connected");
      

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

// EDIT ME!!!!
// *******************************************************************************************************
void initPins() {
  // Examples:
  // pinMode(pin1, INPUT_PULLUP);
  // pinMode(pin2, OUTPUT);
}

// EDIT ME!!!!
// *******************************************************************************************************
void otherSetupStuff() {
  // If you really need to set up something beforehand
  // Remember to use global variables and don't put any here
  // Pins have their own function too
}

// DON'T TOUCH ME!!!
void setup() {
  Serial.begin(115200);
  inintPins();
  otherSetupStuff();

  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

/* Example
void checkSensor() {
  Access your global variables here!
    lightOn = !lightOn;
  Do all your checks and logic as well!
    if (digitalRead(pinSW) == LOW)
  You can write other pins here too!
    digitalWrite(ledPin, lightOn ? HIGH : LOW);
  You can also print to the Serial Terminal!
    Serial.print("Button pressed -> Light ");
    Serial.println(lightOn ? "ON" : "OFF");
  But always make sure to publish the new value!
    publish(brightness_state_topic, String(brightness));
}
End Example */

// EDIT ME!!!!
// *******************************************************************************************************
void checkInputs() {
  // Check the states of input devices]
  // Like Buttons or sensors
  // checkSensor();
}

// EDIT ME!!!!
// *******************************************************************************************************
void otherLoopStuff() {
  // If you really need to do something each loop
  // Remember to take a long time here or in any part of the loop function
    // It will delay reaction to inputs
  // Inputs have their own function too
}

// DON'T TOUCH ME!!!
void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  checkInputs();
  otherLoopStuff();
}
