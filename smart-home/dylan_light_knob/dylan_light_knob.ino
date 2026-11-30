// Dylan Light Knob -- rotary encoder + button + DHT11, talks to HA over MQTT.
// v2: non-blocking reconnects, no retained commands, LWT availability,
//     coalesced brightness steps, and OTA (HA update entity + Arduino IDE).
//
// Release a new version:
//   1. Bump FW_VERSION below.
//   2. Sketch -> Export Compiled Binary.
//   3. Copy build/.../dylan_light_knob.ino.bin to
//        \\<HA>\config\www\firmware\<OTA_FOLDER>\dylan_light_knob.bin
//      and set the version in dylan_light_knob.json there: {"version":"2.0.1"}
//   4. HA -> Settings -> Updates -> Dylan Light Knob -> Install.

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoOTA.h>
#include "secrets.h"

#define FW_VERSION "2.0.0"
#define DEVICE_ID  "dylan_light_knob"

// ==== Topics ====
// Commands are NOT retained (a retained "toggle" replays on every HA restart).
const char* T_STATE    = "home/lights/esp32/state";             // "toggle" / "reset"
const char* T_STEP     = "home/lights/esp32/brightness/step";   // signed int, detents since last send
const char* T_OLD_STEP = "home/lights/esp32/brightness/state";  // v1 topic, cleared on connect
const char* T_TEMP     = "home/sensors/esp32/dylan/temp";
const char* T_HUM      = "home/sensors/esp32/dylan/humidity";
const char* T_AVAIL    = "home/lights/esp32/status";            // "online" / "offline" (LWT)
const char* T_FW_STATE = "home/lights/esp32/fw/state";          // JSON for the HA update entity
const char* T_FW_CMD   = "home/lights/esp32/fw/cmd";            // "install" / "check"
const char* T_RSSI     = "home/lights/esp32/rssi";

// ==== Pins ====
const int PIN_CLK = 14;
const int PIN_DT  = 27;
const int PIN_SW  = 26;
const int PIN_LED = 2;
const int PIN_DHT = 4;

// ==== Timing ====
const uint32_t WIFI_RETRY_MS     = 10000;
const uint32_t WIFI_GIVEUP_MS    = 5UL * 60 * 1000;   // reboot if WiFi is gone this long
const uint32_t MQTT_RETRY_MS     = 3000;
const uint32_t STEP_SEND_MS      = 80;                // coalesce encoder detents
const uint32_t SENSOR_MS         = 30000;
const uint32_t FW_CHECK_MS       = 6UL * 3600 * 1000;
const uint32_t BTN_DEBOUNCE_MS   = 30;
const uint32_t BTN_HOLD_MS       = 1000;              // hold = reset to white 100%

WiFiClient netClient;
PubSubClient mqtt(netClient);
DHT dht(PIN_DHT, DHT11);

// ---- Encoder (interrupt-driven so nothing in loop() can miss a detent) ----
volatile int encSteps = 0;
portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR onEncoder() {
  static uint32_t lastUs = 0;
  uint32_t now = micros();
  if (now - lastUs < 1500) return;          // contact bounce
  lastUs = now;
  portENTER_CRITICAL_ISR(&encMux);
  if (digitalRead(PIN_DT)) encSteps--;      // same direction as v1
  else                     encSteps++;
  portEXIT_CRITICAL_ISR(&encMux);
}

// ---- State ----
uint32_t lastWifiTry = 0, wifiLostSince = 0, lastMqttTry = 0;
uint32_t lastStepSend = 0, lastSensor = 0, lastFwCheck = 0;
bool otaIdeStarted = false;
bool fwInstallRequested = false, fwCheckRequested = false;
String latestVersion = FW_VERSION;

int btnRaw = HIGH, btnStable = HIGH;
uint32_t btnChanged = 0, btnSince = 0;
bool btnHoldFired = false;

uint32_t ledFlashUntil = 0;

// ==========================================================
// LED: solid = connected, slow blink = no WiFi, fast blink = no MQTT,
//      quick off-flash = action sent.
// ==========================================================
void flashLed() { ledFlashUntil = millis() + 60; }

void updateLed() {
  uint32_t now = millis();
  bool on;
  if (now < ledFlashUntil)                    on = false;
  else if (WiFi.status() != WL_CONNECTED)     on = (now / 1000) % 2;
  else if (!mqtt.connected())                 on = (now / 150) % 2;
  else                                        on = true;
  digitalWrite(PIN_LED, on ? HIGH : LOW);
}

// ==========================================================
// MQTT helpers
// ==========================================================
void publishCmd(const char* payload) {
  if (!mqtt.connected()) return;            // drop stale commands rather than replay them later
  mqtt.publish(T_STATE, payload, false);
  flashLed();
}

void publishFwState(bool inProgress, int pct = -1) {
  String j = String("{\"installed_version\":\"" FW_VERSION "\",\"latest_version\":\"") + latestVersion +
             "\",\"in_progress\":" + (inProgress ? "true" : "false");
  if (pct >= 0) j += ",\"update_percentage\":" + String(pct);
  j += "}";
  mqtt.publish(T_FW_STATE, j.c_str(), true);
}

void publishDiscovery() {
  const char* dev =
    "\"dev\":{\"ids\":[\"" DEVICE_ID "\"],\"name\":\"Dylan Light Knob\","
    "\"mf\":\"ESP32 Custom\",\"mdl\":\"Rotary knob + DHT11\",\"sw\":\"" FW_VERSION "\"}";

  String upd = String("{\"name\":\"Firmware\",\"uniq_id\":\"" DEVICE_ID "_fw\",\"dev_cla\":\"firmware\",") +
    "\"stat_t\":\"" + T_FW_STATE + "\",\"cmd_t\":\"" + T_FW_CMD + "\",\"pl_inst\":\"install\"," +
    "\"avty_t\":\"" + T_AVAIL + "\",\"ent_cat\":\"config\"," + dev + "}";
  mqtt.publish("homeassistant/update/" DEVICE_ID "/config", upd.c_str(), true);

  String rssi = String("{\"name\":\"WiFi signal\",\"uniq_id\":\"" DEVICE_ID "_rssi\",") +
    "\"stat_t\":\"" + T_RSSI + "\",\"unit_of_meas\":\"dBm\",\"dev_cla\":\"signal_strength\"," +
    "\"stat_cla\":\"measurement\",\"ent_cat\":\"diagnostic\",\"avty_t\":\"" + T_AVAIL + "\"," + dev + "}";
  mqtt.publish("homeassistant/sensor/" DEVICE_ID "_rssi/config", rssi.c_str(), true);

  String btn = String("{\"name\":\"Check for update\",\"uniq_id\":\"" DEVICE_ID "_fwcheck\",") +
    "\"cmd_t\":\"" + T_FW_CMD + "\",\"pl_prs\":\"check\",\"ent_cat\":\"config\"," +
    "\"avty_t\":\"" + T_AVAIL + "\"," + dev + "}";
  mqtt.publish("homeassistant/button/" DEVICE_ID "_fwcheck/config", btn.c_str(), true);
}

void onMqttMessage(char* topic, byte* payload, unsigned int len) {
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();
  if (strcmp(topic, T_FW_CMD) == 0) {
    if (msg == "install") fwInstallRequested = true;   // done from loop(), not inside the callback
    else if (msg == "check") fwCheckRequested = true;
  }
}

void serviceMqtt() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (mqtt.connected()) { mqtt.loop(); return; }

  uint32_t now = millis();
  if (lastMqttTry && now - lastMqttTry < MQTT_RETRY_MS) return;
  lastMqttTry = now;

  Serial.print("MQTT connecting... ");
  // Unique client ID + last will: the broker marks us offline if we drop.
  if (mqtt.connect(DEVICE_ID, MQTT_USER, MQTT_PASS, T_AVAIL, 1, true, "offline")) {
    Serial.println("ok");
    mqtt.publish(T_AVAIL, "online", true);
    // Wipe the retained commands v1 left behind so HA stops replaying them.
    mqtt.publish(T_STATE, "", true);
    mqtt.publish(T_OLD_STEP, "", true);
    mqtt.subscribe(T_FW_CMD);
    publishDiscovery();
    publishFwState(false);
    fwCheckRequested = true;
  } else {
    Serial.printf("failed rc=%d\n", mqtt.state());
  }
}

// ==========================================================
// WiFi (never blocks loop)
// ==========================================================
void serviceWifi() {
  uint32_t now = millis();
  if (WiFi.status() == WL_CONNECTED) {
    wifiLostSince = 0;
    if (!otaIdeStarted) {                     // ArduinoOTA needs WiFi up for mDNS
      ArduinoOTA.begin();
      otaIdeStarted = true;
      Serial.print("WiFi up, IP ");
      Serial.println(WiFi.localIP());
    }
    return;
  }
  if (!wifiLostSince) wifiLostSince = now;
  if (now - wifiLostSince > WIFI_GIVEUP_MS) {
    Serial.println("WiFi gone too long, rebooting");
    ESP.restart();
  }
  if (now - lastWifiTry > WIFI_RETRY_MS) {
    lastWifiTry = now;
    Serial.println("WiFi reconnecting...");
    WiFi.reconnect();
  }
}

// ==========================================================
// OTA via HA: version check + pull install
// ==========================================================
void checkLatestVersion() {
  HTTPClient http;
  http.setTimeout(3000);
  if (!http.begin(netClient, OTA_BASE_URL "/" DEVICE_ID ".json")) return;
  int code = http.GET();
  if (code == 200) {
    String body = http.getString();           // {"version":"2.0.1"}
    int k = body.indexOf("\"version\"");
    int a = body.indexOf('"', body.indexOf(':', k) + 1);
    int b = body.indexOf('"', a + 1);
    if (k >= 0 && a >= 0 && b > a) latestVersion = body.substring(a + 1, b);
  } else {
    Serial.printf("Version check HTTP %d\n", code);
  }
  http.end();
  publishFwState(false);
}

void stopEncoderForFlash() { detachInterrupt(digitalPinToInterrupt(PIN_CLK)); }  // ISR can't run while flash is busy

void installFromHA() {
  Serial.println("Installing update from HA...");
  publishFwState(true, 0);
  stopEncoderForFlash();

  static int lastPct = -1;
  httpUpdate.onProgress([](int cur, int total) {
    int pct = total > 0 ? (cur * 100L) / total : 0;
    if (pct / 5 != lastPct / 5) {             // every 5%: progress bar in HA
      lastPct = pct;
      publishFwState(true, pct);
      mqtt.loop();
    }
    digitalWrite(PIN_LED, (cur / 4096) % 2);  // flicker while flashing
  });
  httpUpdate.rebootOnUpdate(true);

  t_httpUpdate_return r = httpUpdate.update(netClient, OTA_BASE_URL "/" DEVICE_ID ".bin");
  // Only reached on failure (success reboots).
  Serial.printf("Update failed (%d): %s\n", httpUpdate.getLastError(),
                httpUpdate.getLastErrorString().c_str());
  attachInterrupt(digitalPinToInterrupt(PIN_CLK), onEncoder, FALLING);
  publishFwState(false);
  (void)r;
}

// ==========================================================
// Inputs
// ==========================================================
void handleEncoder() {
  if (millis() - lastStepSend < STEP_SEND_MS) return;
  int steps;
  portENTER_CRITICAL(&encMux);
  steps = encSteps;
  encSteps = 0;
  portEXIT_CRITICAL(&encMux);
  if (steps == 0) return;
  lastStepSend = millis();
  steps = constrain(steps, -10, 10);
  if (mqtt.connected()) {
    mqtt.publish(T_STEP, String(steps).c_str(), false);
    flashLed();
  }
}

// short press = toggle (on release), hold 1 s = reset (fires while held)
void handleButton() {
  uint32_t now = millis();
  int r = digitalRead(PIN_SW);
  if (r != btnRaw) { btnRaw = r; btnChanged = now; }
  if (r != btnStable && now - btnChanged >= BTN_DEBOUNCE_MS) {
    btnStable = r;
    if (r == LOW) { btnSince = now; btnHoldFired = false; }
    else if (!btnHoldFired) publishCmd("toggle");
  }
  if (btnStable == LOW && !btnHoldFired && now - btnSince >= BTN_HOLD_MS) {
    btnHoldFired = true;
    publishCmd("reset");
  }
}

void handleSensors() {
  if (millis() - lastSensor < SENSOR_MS) return;
  lastSensor = millis();
  if (mqtt.connected()) mqtt.publish(T_RSSI, String(WiFi.RSSI()).c_str(), true);
  float h = dht.readHumidity();
  float t = dht.readTemperature(true);       // F, same as v1
  if (isnan(h) || isnan(t)) { Serial.println("DHT read failed"); return; }
  if (mqtt.connected()) {
    mqtt.publish(T_TEMP, String(t, 1).c_str(), true);
    mqtt.publish(T_HUM, String(h, 0).c_str(), true);
  }
}

// ==========================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_CLK, INPUT_PULLUP);
  pinMode(PIN_DT, INPUT_PULLUP);
  pinMode(PIN_SW, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_CLK), onEncoder, FALLING);
  Serial.printf("\nDylan Light Knob v%s\n", FW_VERSION);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(DEVICE_ID);
  WiFi.setSleep(false);                      // modem sleep adds 100-300 ms latency
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  mqtt.setServer(MQTT_HOST, 1883);
  mqtt.setCallback(onMqttMessage);
  mqtt.setBufferSize(768);                   // discovery payloads are bigger than the 256 default
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(2);

  ArduinoOTA.setHostname(DEVICE_ID);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([]() {
    stopEncoderForFlash();
    if (mqtt.connected()) publishFwState(true, 0);
  });
  ArduinoOTA.onError([](ota_error_t e) {
    attachInterrupt(digitalPinToInterrupt(PIN_CLK), onEncoder, FALLING);
  });

  dht.begin();
}

void loop() {
  serviceWifi();
  serviceMqtt();
  if (otaIdeStarted) ArduinoOTA.handle();

  handleEncoder();
  handleButton();
  handleSensors();

  if (mqtt.connected()) {
    if (fwCheckRequested || millis() - lastFwCheck > FW_CHECK_MS) {
      fwCheckRequested = false;
      lastFwCheck = millis();
      checkLatestVersion();
    }
    if (fwInstallRequested) {
      fwInstallRequested = false;
      installFromHA();
    }
  }
  updateLed();
}
