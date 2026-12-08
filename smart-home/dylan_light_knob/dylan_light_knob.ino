// Dylan Light Knob v3: ESP-NOW node on the apartment mesh (Channel 6).
// Rotary encoder + button + DHT11. Packets go to the ESP-NOW gateway, which
// publishes them verbatim to MQTT, so HA topics and automations are unchanged from v2.
//
// Changes from v2:
//   - No Wi-Fi/MQTT connection: no reconnect lag, no "offline" knob.
//   - No secrets.h: the .bin no longer contains Wi-Fi/MQTT credentials.
//   - OTA comes from the gateway web UI (http://<GATEWAY_IP>/). Stage the .bin for
//     "dylan_light_knob", then turn the knob or wait at most 60 s for the heartbeat.
//   - Reports ota_ok / ota_fail so the gateway can verify the update.
//
// Board: ESP32 Dev Module, partition scheme with OTA (the default "4MB with spiffs" works).
// Builds on Arduino-ESP32 core 2.x or 3.x. Needs the Adafruit DHT library.

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Update.h>
#include <DHT.h>

#define FW_VERSION  "3.0.3"
#define DEVICE_ID   "dylan_light_knob"
#define ESPNOW_CHAN 6

// ==== Topics (same as v2, so the existing HA automations keep working) ====
const char* T_STATE = "home/lights/esp32/state";            // "toggle" / "reset"
const char* T_STEP  = "home/lights/esp32/brightness/step";  // signed int, detents since last send
const char* T_TEMP  = "home/sensors/esp32/dylan/temp";      // degrees F
const char* T_HUM   = "home/sensors/esp32/dylan/humidity";  // %
const char* T_AVAIL = "home/lights/esp32/status";           // heartbeat + OTA handshake
#define STATUS_JSON "{\"status\":\"online\",\"fw\":\"" FW_VERSION "\"}"

// ==== Pins (unchanged) ====
const int PIN_CLK = 14;
const int PIN_DT  = 27;
const int PIN_SW  = 26;
const int PIN_LED = 2;
const int PIN_DHT = 4;

// ==== Timing ====
const uint32_t STEP_SEND_MS      = 150;     // coalesce encoder detents (each HA light call takes ~0.5 s)
const uint32_t SENSOR_MS         = 30000;
const uint32_t HEARTBEAT_MS      = 60000;   // a staged OTA starts within this long
const uint32_t BTN_DEBOUNCE_MS   = 30;
const uint32_t BTN_HOLD_MS       = 1000;    // hold = reset
const uint32_t OTA_TIMEOUT_MS    = 90000;   // give up if the stream stalls

// ==== Mesh packet structs (must match gateway, bridge & repeaters byte for byte) ====
typedef struct __attribute__((packed)) struct_message {
    char topic[64];
    char device_id[32];
    char payload[64];
    uint32_t msg_id;
    uint8_t origin_mac[6];
} struct_message;

typedef struct __attribute__((packed)) ota_packet_t {
    uint8_t packet_type;   // 0=START, 1=DATA, 2=DONE, 3=OTA_PENDING
    uint16_t seq_num;
    uint32_t total_size;
    uint16_t total_chunks;
    uint8_t payload[200];
    uint8_t length;
    uint8_t target_mac[6];
    uint16_t transfer_id;
} ota_packet_t;

const uint8_t BROADCAST[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
uint8_t selfMac[6];
uint32_t msgCounter;

DHT dht(PIN_DHT, DHT11);

// ---- OTA packets are queued from the radio callback and handled in loop(),
//      so flash writes never block the Wi-Fi task ----
QueueHandle_t otaQueue;
bool otaMode = false, otaInProgress = false;
uint32_t otaLastPacketMs = 0, otaReceivedBytes = 0;
uint16_t otaExpectedSeq = 0;

// ---- Encoder: full quadrature decoding on both pins ----
// v1/v2 sampled DT on each CLK falling edge, so contact bounce read as alternating
// +1/-1 steps (the light brightened and dimmed on one turn). This decodes every
// valid Gray-code transition: bounce cancels itself out, and a detent only counts
// once the knob settles back at rest (both pins high) after moving 2+ transitions,
// or after a full 4-transition cycle.
volatile int encSteps = 0;
portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;
static const int8_t QDEC[16] = { 0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0 };  // sign matches v1/v2

void IRAM_ATTR onEncoder() {
  static uint8_t state = 0b11;
  static int8_t accum = 0;
  uint8_t now = (digitalRead(PIN_CLK) << 1) | digitalRead(PIN_DT);
  if (now == state) return;
  accum += QDEC[(state << 2) | now];
  state = now;
  int step = 0;
  if (accum >= 4 || (now == 0b11 && accum >= 2))        step = 1;
  else if (accum <= -4 || (now == 0b11 && accum <= -2)) step = -1;
  if (step || now == 0b11) accum = 0;
  if (step) {
    portENTER_CRITICAL_ISR(&encMux);
    encSteps += step;
    portEXIT_CRITICAL_ISR(&encMux);
  }
}

void attachEncoder() {
  attachInterrupt(digitalPinToInterrupt(PIN_CLK), onEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_DT), onEncoder, CHANGE);
}
void detachEncoder() {
  detachInterrupt(digitalPinToInterrupt(PIN_CLK));
  detachInterrupt(digitalPinToInterrupt(PIN_DT));
}

// ---- State ----
uint32_t lastStepSend = 0, lastSensor = 0, lastHeartbeat = 0;
int btnRaw = HIGH, btnStable = HIGH;
uint32_t btnChanged = 0, btnSince = 0;
bool btnHoldFired = false;

// ==========================================================
// The onboard blue LED stays off (it lights up the bedroom). The red power LED is
// wired straight to 3.3 V on the DevKit, so firmware can't turn it off.
// ==========================================================

// ==========================================================
// ESP-NOW send / receive
// ==========================================================
// ESP-NOW broadcasts have no ACK or retry, and readings were going missing from the
// bedroom. Each message goes out MESH_REPEATS times with the same msg_id; the
// gateway's 500 ms (device_id, msg_id) filter keeps exactly one copy.
const int MESH_REPEATS   = 3;
const int MESH_REPEAT_MS = 15;

void sendMesh(const char* topic, const char* payload) {
  // keep separate messages apart too, so a burst doesn't overrun the radio queue
  static uint32_t lastSendMs = 0;
  uint32_t since = millis() - lastSendMs;
  if (lastSendMs && since < 40) delay(40 - since);

  struct_message msg;
  memset(&msg, 0, sizeof(msg));
  strncpy(msg.topic, topic, sizeof(msg.topic) - 1);
  strncpy(msg.device_id, DEVICE_ID, sizeof(msg.device_id) - 1);
  strncpy(msg.payload, payload, sizeof(msg.payload) - 1);
  msg.msg_id = ++msgCounter;
  memcpy(msg.origin_mac, selfMac, 6);
  for (int i = 0; i < MESH_REPEATS; i++) {
    if (i) delay(MESH_REPEAT_MS);
    esp_now_send(BROADCAST, (uint8_t*)&msg, sizeof(msg));
  }
  lastSendMs = millis();
}

// Callback signature changed in Arduino-ESP32 core 3.x; this builds on 2.x and 3.x.
#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onDataRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
#else
void onDataRecv(const uint8_t* mac, const uint8_t* data, int len) {
#endif
  if (len != sizeof(ota_packet_t)) return;                  // telemetry from other nodes: ignore
  const ota_packet_t* pkt = (const ota_packet_t*)data;
  if (memcmp(pkt->target_mac, selfMac, 6) != 0) return;   // OTA for someone else
  xQueueSend(otaQueue, pkt, 0);
}

// ==========================================================
// OTA (gateway-driven, matches the mesh protocol)
// ==========================================================
void otaEnter() {
  if (otaMode) return;
  otaMode = true;
  otaInProgress = false;
  otaLastPacketMs = millis();
  detachEncoder();                                          // no ISR while flash is busy
  Serial.println("OTA_PENDING -> ota_ready");
  sendMesh(T_AVAIL, "ota_ready");
}

void otaExit(const char* result) {
  if (otaInProgress) Update.abort();
  otaInProgress = false;
  otaMode = false;
  if (result) sendMesh(T_AVAIL, result);
  encSteps = 0;
  attachEncoder();
}

void handleOtaPacket(const ota_packet_t& p) {
  if (p.packet_type == 3) { otaEnter(); return; }           // OTA_PENDING
  if (!otaMode) return;
  otaLastPacketMs = millis();

  if (p.packet_type == 0) {                                 // START
    if (otaInProgress) Update.abort();
    otaExpectedSeq = 0;
    otaReceivedBytes = 0;
    otaInProgress = Update.begin(p.total_size ? p.total_size : UPDATE_SIZE_UNKNOWN);
    Serial.printf("OTA START %u bytes, %u chunks (%s)\n", (unsigned)p.total_size,
                  p.total_chunks, otaInProgress ? "ok" : Update.errorString());
    if (!otaInProgress) otaExit("ota_fail");
  }
  else if (p.packet_type == 1 && otaInProgress) {           // DATA (repeats with old seq are ignored)
    if (p.seq_num != otaExpectedSeq) return;
    if (Update.write((uint8_t*)p.payload, p.length) != p.length) {
      Serial.println("OTA write failed");
      otaExit("ota_fail");
      return;
    }
    otaReceivedBytes += p.length;
    otaExpectedSeq++;
  }
  else if (p.packet_type == 2 && otaInProgress) {           // DONE
    if (p.seq_num == otaExpectedSeq && p.total_size == otaReceivedBytes && Update.end(true)) {
      Serial.printf("OTA OK (%u bytes), rebooting\n", (unsigned)otaReceivedBytes);
      otaInProgress = false;
      sendMesh(T_AVAIL, "ota_ok");
      delay(200);                                           // let the frame leave the radio
      ESP.restart();
    } else {
      Serial.printf("OTA verify failed (%u/%u bytes, seq %u/%u)\n",
                    (unsigned)otaReceivedBytes, (unsigned)p.total_size, otaExpectedSeq, p.seq_num);
      otaExit("ota_fail");
    }
  }
}

void serviceOta() {
  ota_packet_t p;
  while (xQueueReceive(otaQueue, &p, 0) == pdTRUE) handleOtaPacket(p);
  // The gateway only streams after it hears ota_ready; on a lossy link one copy can vanish,
  // so repeat it every 2 s until START arrives.
  static uint32_t lastReadyMs = 0;
  if (otaMode && !otaInProgress && millis() - lastReadyMs > 2000) {
    lastReadyMs = millis();
    sendMesh(T_AVAIL, "ota_ready");
  }
  if (otaMode && millis() - otaLastPacketMs > OTA_TIMEOUT_MS) {
    Serial.println("OTA timed out");
    otaExit(nullptr);
  }
}

// ==========================================================
// Inputs (same behavior as v2)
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
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", steps);
  sendMesh(T_STEP, buf);
}

// short press = toggle (on release), hold 1 s = reset (fires while held)
void handleButton() {
  uint32_t now = millis();
  int r = digitalRead(PIN_SW);
  if (r != btnRaw) { btnRaw = r; btnChanged = now; }
  if (r != btnStable && now - btnChanged >= BTN_DEBOUNCE_MS) {
    btnStable = r;
    if (r == LOW) { btnSince = now; btnHoldFired = false; }
    else if (!btnHoldFired) sendMesh(T_STATE, "toggle");
  }
  if (btnStable == LOW && !btnHoldFired && now - btnSince >= BTN_HOLD_MS) {
    btnHoldFired = true;
    sendMesh(T_STATE, "reset");
  }
}

void handleSensors() {
  if (millis() - lastSensor < SENSOR_MS) return;
  lastSensor = millis();
  float h = dht.readHumidity();
  float t = dht.readTemperature(true);       // F, same as v1/v2
  if (isnan(h) || isnan(t)) { Serial.println("DHT read failed"); return; }
  char buf[16];
  snprintf(buf, sizeof(buf), "%.1f", t);
  sendMesh(T_TEMP, buf);
  snprintf(buf, sizeof(buf), "%.0f", h);
  sendMesh(T_HUM, buf);
}

void handleHeartbeat() {
  if (millis() - lastHeartbeat < HEARTBEAT_MS) return;
  lastHeartbeat = millis();
  sendMesh(T_AVAIL, STATUS_JSON);            // also lets a staged OTA start within 60 s
}

// ==========================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_CLK, INPUT_PULLUP);
  pinMode(PIN_DT, INPUT_PULLUP);
  pinMode(PIN_SW, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.printf("\nDylan Light Knob v%s (ESP-NOW ch %d)\n", FW_VERSION, ESPNOW_CHAN);

  otaQueue = xQueueCreate(24, sizeof(ota_packet_t));
  msgCounter = esp_random() & 0xFFFF;        // fresh IDs after a reboot, so the gateway's dedup never eats them

  // Radio on, locked to Channel 6, never joins Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.setSleep(false);
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(ESPNOW_CHAN, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
  esp_wifi_get_mac(WIFI_IF_STA, selfMac);
  Serial.printf("MAC %02X:%02X:%02X:%02X:%02X:%02X\n",
                selfMac[0], selfMac[1], selfMac[2], selfMac[3], selfMac[4], selfMac[5]);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed, rebooting");
    delay(1000);
    ESP.restart();
  }
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST, 6);
  peer.channel = ESPNOW_CHAN;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
  esp_now_register_recv_cb(onDataRecv);

  dht.begin();
  attachEncoder();

  sendMesh(T_AVAIL, STATUS_JSON);            // registers the knob in the gateway's device list
  lastHeartbeat = millis();
  lastSensor = millis() - SENSOR_MS + 2000;  // first DHT reading 2 s after boot
}

void loop() {
  serviceOta();
  if (!otaMode) {
    handleEncoder();
    handleButton();
    handleSensors();
    handleHeartbeat();
  }
  delay(1);
}
