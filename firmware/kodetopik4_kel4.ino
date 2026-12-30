#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <VL53L0X.h>

// ===================== 1. KONFIGURASI WI-FI =====================
const char* WIFI_SSID = ""; // nama wifi
const char* WIFI_PASS = ""; // password wifi

// ===================== 2. KONFIGURASI AZURE IOT HUB =====================
#define IOT_HUB_NAME   "kel10iothub"
#define DEVICE_ID      "Occupancy-Kel10"

const char* MQTT_SERVER    = IOT_HUB_NAME ".azure-devices.net";
const int   MQTT_PORT      = 8883;
const char* MQTT_CLIENT    = DEVICE_ID;
const char* MQTT_USER      = IOT_HUB_NAME ".azure-devices.net/" DEVICE_ID "/?api-version=2021-04-12";
const char* MQTT_PASS      = ""; // SAS Token asli Occupancy-Kel10
const char* MQTT_TOPIC_PUB = "devices/" DEVICE_ID "/messages/events/";

// ===================== 3. PIN NODEMCU ESP8266 =====================
#define I2C_SDA    D2
#define I2C_SCL    D1
#define XSHUT_A    D5   // ToF A - luar pintu
#define XSHUT_B    D6   // ToF B - dalam pintu
#define PIN_PIR    D7   // PIR HC-SR501 OUT
#define PIN_RELAY  D0   // Relay IN

// ===================== 4. PARAMETER DETEKSI =====================
const int THRESHOLD_MM             = 700;    // Jarak deteksi orang lewat (mm)
const unsigned long FSM_TIMEOUT    = 1500;   // Batas waktu perpindahan A<->B (ms)
const unsigned long PIR_TIMEOUT    = 30000;  // Koreksi ke 0 jika 30 detik tanpa gerak (demo)
const unsigned long RELAY_DEBOUNCE = 1500;   // Anti kedip saat ON (ms)
const unsigned long PUB_INTERVAL   = 5000;   // Kirim status berkala tiap 5 detik

// ===================== 5. OBJEK & VARIABEL =====================
VL53L0X tofA;
VL53L0X tofB;
BearSSL::WiFiClientSecure espClient;
PubSubClient mqttClient(espClient);

int occupancy = 0;
uint32_t seqNum = 0;
bool relayState = false;
unsigned long lastRelayChange = 0;
unsigned long lastPirMotion = 0;
unsigned long lastPubTime = 0;
unsigned long lastReconnectAttempt = 0;

// Buffer filter median 3 sampel
int bufA[3] = {1000, 1000, 1000};
int bufB[3] = {1000, 1000, 1000};
int bufIdx = 0;

// FSM arah
enum FsmState { IDLE, TRIGGERED_A, TRIGGERED_B };
FsmState fsmState = IDLE;
unsigned long fsmStartTime = 0;

// Variabel pembanding TANPA STATE (khusus log Serial E1, tidak dikirim ke Dashboard)
bool prevDetectA = false;
bool prevDetectB = false;

// Store-and-forward buffer (10 pesan)
const int QUEUE_SIZE = 10;
String msgQueue[QUEUE_SIZE];
int qHead = 0, qTail = 0, qCount = 0;

// ===================== 6. FUNGSI BANTU =====================
int median3(int a, int b, int c) {
  if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
  if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
  return c;
}

void enqueueMsg(const String& payload) {
  if (qCount < QUEUE_SIZE) {
    msgQueue[qTail] = payload;
    qTail = (qTail + 1) % QUEUE_SIZE;
    qCount++;
  }
}

void flushQueue() {
  while (qCount > 0 && mqttClient.connected()) {
    if (mqttClient.publish(MQTT_TOPIC_PUB, msgQueue[qHead].c_str())) {
      qHead = (qHead + 1) % QUEUE_SIZE;
      qCount--;
    } else {
      break;
    }
  }
}

void sendTelemetry(const char* eventType, bool pirActive) {
  seqNum++;
  char payload[180];
  snprintf(payload, sizeof(payload),
           "{\"seq\":%lu,\"occupancy\":%d,\"relay\":%d,\"pir\":%d,\"event\":\"%s\"}",
           (unsigned long)seqNum, occupancy, relayState ? 1 : 0, pirActive ? 1 : 0, eventType);

  Serial.print("[DATA] ");
  Serial.println(payload);

  if (mqttClient.connected()) {
    flushQueue();
    if (!mqttClient.publish(MQTT_TOPIC_PUB, payload)) {
      enqueueMsg(String(payload));
      Serial.println("[QUEUE] Gagal kirim, disimpan ke buffer.");
    }
  } else {
    enqueueMsg(String(payload));
    Serial.println("[QUEUE] Offline, disimpan ke buffer.");
  }
}

// Relay Active-LOW (2TY / S8550): langsung mati (INPUT) tanpa nunggu debounce saat OFF
void updateRelay(bool desiredState) {
  if (desiredState != relayState) {
    if (!desiredState) {
      // Langsung MATI seketika
      relayState = false;
      lastRelayChange = millis();
      pinMode(PIN_RELAY, INPUT);
      Serial.println("[RELAY] OFF (Lampu Mati)");
    } else if (millis() - lastRelayChange >= RELAY_DEBOUNCE) {
      // NYALA dengan debounce
      relayState = true;
      lastRelayChange = millis();
      pinMode(PIN_RELAY, OUTPUT);
      digitalWrite(PIN_RELAY, LOW);
      Serial.println("[RELAY] ON (Lampu Nyala)");
    }
  }
}

void connectWiFi() {
  Serial.printf("[WIFI] Menghubungkan ke %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(400);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("\n[WIFI] Terhubung! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n[WIFI] Belum terhubung, lanjut mode lokal.");
  }
}

void reconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastReconnectAttempt < 5000) return;
  lastReconnectAttempt = millis();

  Serial.print("[MQTT] Konek ke Azure IoT Hub...");
  if (mqttClient.connect(MQTT_CLIENT, MQTT_USER, MQTT_PASS)) {
    Serial.println(" BERHASIL!");
    flushQueue();
  } else {
    char errBuf[120];
    espClient.getLastSSLError(errBuf, sizeof(errBuf));
    Serial.printf(" Gagal, rc=%d | SSL: %s\n", mqttClient.state(), errBuf);
  }
}

// ===================== 7. SETUP =====================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Room Occupancy Counter - ESP8266 + Azure IoT Hub ===");

  pinMode(PIN_PIR, INPUT);

  // Awal langsung MATI (mode INPUT / pin dilepas)
  pinMode(PIN_RELAY, INPUT);

  pinMode(XSHUT_A, OUTPUT);
  pinMode(XSHUT_B, OUTPUT);
  digitalWrite(XSHUT_A, LOW);
  digitalWrite(XSHUT_B, LOW);
  delay(100);

  Wire.begin(I2C_SDA, I2C_SCL);

  // Inisialisasi ToF A -> alamat 0x30
  digitalWrite(XSHUT_A, HIGH);
  delay(50);
  if (!tofA.init()) {
    Serial.println("[ERROR] ToF A (D5) gagal diinisialisasi!");
  } else {
    tofA.setAddress(0x30);
    tofA.setTimeout(500);
    tofA.startContinuous();
    Serial.println("[OK] ToF A siap di alamat 0x30");
  }

  // Inisialisasi ToF B -> alamat 0x31
  digitalWrite(XSHUT_B, HIGH);
  delay(50);
  if (!tofB.init()) {
    Serial.println("[ERROR] ToF B (D6) gagal diinisialisasi!");
  } else {
    tofB.setAddress(0x31);
    tofB.setTimeout(500);
    tofB.startContinuous();
    Serial.println("[OK] ToF B siap di alamat 0x31");
  }

  connectWiFi();

  // Konfigurasi TLS BearSSL & MQTT ke Azure (port 8883)
  espClient.setInsecure();
  espClient.setBufferSizes(4096, 1024);
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setBufferSize(512);
  mqttClient.setKeepAlive(60);
  mqttClient.setSocketTimeout(15);

  lastPirMotion = millis();
}

// ===================== 8. LOOP =====================
void loop() {
  if (!mqttClient.connected()) {
    reconnectMQTT();
  } else {
    mqttClient.loop();
  }

  // Baca kedua sensor ToF dan haluskan dengan filter median
  int rawA = tofA.readRangeContinuousMillimeters();
  int rawB = tofB.readRangeContinuousMillimeters();
  if (tofA.timeoutOccurred()) rawA = 2000;
  if (tofB.timeoutOccurred()) rawB = 2000;

  bufA[bufIdx] = rawA;
  bufB[bufIdx] = rawB;
  bufIdx = (bufIdx + 1) % 3;

  int distA = median3(bufA[0], bufA[1], bufA[2]);
  int distB = median3(bufB[0], bufB[1], bufB[2]);

  bool detectA = (distA > 0 && distA < THRESHOLD_MM);
  bool detectB = (distB > 0 && distB < THRESHOLD_MM);
  bool pirActive = (digitalRead(PIN_PIR) == HIGH);

  // --- Pembanding TANPA STATE (hanya lihat sensor mana yang terpicu duluan) ---
  if (detectA && !prevDetectA && !detectB) {
    Serial.println("[NoState] ENTER (+1)");
  } else if (detectB && !prevDetectB && !detectA) {
    Serial.println("[NoState] EXIT (-1)");
  }
  prevDetectA = detectA;
  prevDetectB = detectB;

  if (pirActive) {
    lastPirMotion = millis();
  }

  // FSM arah masuk (A -> B) & keluar (B -> A)
  switch (fsmState) {
    case IDLE:
      if (detectA && !detectB) {
        fsmState = TRIGGERED_A;
        fsmStartTime = millis();
      } else if (detectB && !detectA) {
        fsmState = TRIGGERED_B;
        fsmStartTime = millis();
      }
      break;

    case TRIGGERED_A:
      if (detectB) {
        occupancy++;
        lastPirMotion = millis();
        fsmState = IDLE;
        Serial.printf("[FSM] Orang MASUK -> occupancy = %d\n", occupancy);
        sendTelemetry("ENTER", pirActive);
        delay(350);
      } else if (millis() - fsmStartTime > FSM_TIMEOUT) {
        fsmState = IDLE;
        Serial.println("[FSM] BATAL/TIMEOUT -> NONE (0)");
      }
      break;

    case TRIGGERED_B:
      if (detectA) {
        if (occupancy > 0) occupancy--;
        fsmState = IDLE;
        Serial.printf("[FSM] Orang KELUAR -> occupancy = %d\n", occupancy);
        sendTelemetry("EXIT", pirActive);
        delay(350);
      } else if (millis() - fsmStartTime > FSM_TIMEOUT) {
        fsmState = IDLE;
        Serial.println("[FSM] BATAL/TIMEOUT -> NONE (0)");
      }
      break;
  }

  // Validasi PIR: koreksi ke 0 jika tidak ada gerakan melewati timeout
  if (occupancy > 0 && (millis() - lastPirMotion > PIR_TIMEOUT)) {
    occupancy = 0;
    Serial.println("[PIR] Timeout tanpa gerak -> reset occupancy = 0");
    sendTelemetry("PIR_RESET", false);
  }

  // Kendali Relay
  updateRelay(occupancy > 0);

  // Kirim status berkala tiap 5 detik
  if (millis() - lastPubTime >= PUB_INTERVAL) {
    lastPubTime = millis();
    sendTelemetry("PERIODIC", pirActive);
  }

  delay(20);
}
