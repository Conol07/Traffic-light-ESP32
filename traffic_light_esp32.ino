/*
 ╔══════════════════════════════════════════════════════════════════╗
 ║         TrafficOS — ESP32 Firmware v1.1                         ║
 ║   Firebase Realtime Database + LED Traffic Light (Live)         ║
 ╚══════════════════════════════════════════════════════════════════╝

 WIRING:
   GPIO 25  →  330Ω resistor  →  RED LED    →  GND
   GPIO 26  →  330Ω resistor  →  YELLOW LED →  GND
   GPIO 27  →  330Ω resistor  →  GREEN LED  →  GND

 LIBRARIES:
   - Firebase ESP Client by Mobizt
   - ArduinoJson

 BOARD:
   - ESP32 Dev Module
*/

#include <Arduino.h>
#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

// ─────────────────────────────────────────────────────────────
// PIN DEFINITIONS
// ─────────────────────────────────────────────────────────────
#define PIN_RED     25
#define PIN_YELLOW  26
#define PIN_GREEN   27

// ─────────────────────────────────────────────────────────────
// WIFI CREDENTIALS
// ─────────────────────────────────────────────────────────────
#define WIFI_SSID   "PLDTHOMEFIBRd3saY"
#define WIFI_PASS   "PLDTWIFIS5R4E"

// ─────────────────────────────────────────────────────────────
// FIREBASE CONFIG
// IMPORTANT:
// 1. Enable Anonymous Auth in Firebase Console
// 2. Database rules can be open temporarily for testing
// ─────────────────────────────────────────────────────────────
#define API_KEY       "AIzaSyBJK-3sitbY10QJWdBNsIiKHApo3fN5xEE"
#define DATABASE_URL  "https://trafficos-1c803-default-rtdb.asia-southeast1.firebasedatabase.app/"

// ─────────────────────────────────────────────────────────────
// AUTO MODE DURATIONS (milliseconds)
// ─────────────────────────────────────────────────────────────
#define DUR_RED      10000
#define DUR_YELLOW    3000
#define DUR_GREEN    10000

// ─────────────────────────────────────────────────────────────
// FIREBASE OBJECTS
// ─────────────────────────────────────────────────────────────
FirebaseData fbdo;
FirebaseData stream;
FirebaseAuth auth;
FirebaseConfig config;

// ─────────────────────────────────────────────────────────────
// STATE VARIABLES
// ─────────────────────────────────────────────────────────────
String currentState = "red";
String currentMode  = "auto";

bool firebaseReady = false;
bool streamStarted = false;
bool signupOK      = false;

unsigned long autoTimer  = 0;
unsigned long currentDur = DUR_RED;

// ─────────────────────────────────────────────────────────────
// LED CONTROL
// ─────────────────────────────────────────────────────────────
void allOff() {
  digitalWrite(PIN_RED, LOW);
  digitalWrite(PIN_YELLOW, LOW);
  digitalWrite(PIN_GREEN, LOW);
}

void applyLight(const String& state) {
  allOff();

  if (state == "red") {
    digitalWrite(PIN_RED, HIGH);
  } else if (state == "yellow") {
    digitalWrite(PIN_YELLOW, HIGH);
  } else if (state == "green") {
    digitalWrite(PIN_GREEN, HIGH);
  }

  Serial.printf("[LED] → %s\n", state.c_str());
}

unsigned long durationOf(const String& state) {
  if (state == "red") return DUR_RED;
  if (state == "yellow") return DUR_YELLOW;
  return DUR_GREEN;
}

String nextState(const String& state) {
  if (state == "red") return "green";
  if (state == "green") return "yellow";
  return "red";
}

// ─────────────────────────────────────────────────────────────
// FIREBASE WRITE
// ─────────────────────────────────────────────────────────────
void writeStateToFirebase(const String& state, const String& mode) {
  if (!Firebase.ready()) {
    Serial.println("[FB] Not ready, skipping write");
    return;
  }

  if (!Firebase.RTDB.setString(&fbdo, "/traffic_light/state", state)) {
    Serial.printf("[FB] Write state failed: %s\n", fbdo.errorReason().c_str());
  }

  if (!Firebase.RTDB.setString(&fbdo, "/traffic_light/mode", mode)) {
    Serial.printf("[FB] Write mode failed: %s\n", fbdo.errorReason().c_str());
  }
}

// ─────────────────────────────────────────────────────────────
// FIREBASE STREAM CALLBACK
// ─────────────────────────────────────────────────────────────
void streamCallback(FirebaseStream data) {
  Serial.printf("[FB] Stream path: %s | type: %s\n",
                data.dataPath().c_str(),
                data.dataType().c_str());

  if (data.dataType() == "json") {
    FirebaseJson &json = data.jsonObject();
    FirebaseJsonData result;

    if (json.get(result, "state") && result.type == "string") {
      String newState = result.stringValue;
      if (newState != currentState) {
        currentState = newState;
        applyLight(currentState);
        autoTimer = millis();
        currentDur = durationOf(currentState);
        Serial.printf("[FB] state update → %s\n", currentState.c_str());
      }
    }

    if (json.get(result, "mode") && result.type == "string") {
      currentMode = result.stringValue;
      Serial.printf("[FB] mode update  → %s\n", currentMode.c_str());
    }
  }
  else if (data.dataType() == "string") {
    if (data.dataPath() == "/state") {
      currentState = data.stringData();
      applyLight(currentState);
      autoTimer = millis();
      currentDur = durationOf(currentState);
      Serial.printf("[FB] state update → %s\n", currentState.c_str());
    }

    if (data.dataPath() == "/mode") {
      currentMode = data.stringData();
      Serial.printf("[FB] mode update  → %s\n", currentMode.c_str());
    }
  }
}

void streamTimeoutCallback(bool timeout) {
  if (timeout) {
    Serial.println("[FB] Stream timeout, trying to continue...");
  }
}

// ─────────────────────────────────────────────────────────────
// WIFI CONNECT
// ─────────────────────────────────────────────────────────────
void connectWiFi() {
  Serial.printf("\n[WiFi] Connecting to %s", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 40) {
    delay(500);
    Serial.print(".");
    tries++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\n[WiFi] Failed. Restarting in 5 seconds...");
    delay(5000);
    ESP.restart();
  }
}

// ─────────────────────────────────────────────────────────────
// FIREBASE INIT
// ─────────────────────────────────────────────────────────────
void initFirebase() {
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  config.token_status_callback = tokenStatusCallback;

  Serial.print("[FB] Anonymous sign-up");

  if (Firebase.signUp(&config, &auth, "", "")) {
    Serial.println(" OK");
    signupOK = true;
  } else {
    Serial.println(" FAILED");
    Serial.printf("[FB] Signup error: %s\n", config.signer.signupError.message.c_str());
    signupOK = false;
    return;
  }

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  Serial.print("[FB] Waiting for Firebase");
  int t = 0;
  while (!Firebase.ready() && t < 40) {
    Serial.print(".");
    delay(500);
    t++;
  }
  Serial.println();

  if (Firebase.ready()) {
    firebaseReady = true;
    Serial.println("[FB] Ready!");

    writeStateToFirebase(currentState, currentMode);

    // create default paths if needed
    Firebase.RTDB.setString(&fbdo, "/traffic_light/state", currentState);
    Firebase.RTDB.setString(&fbdo, "/traffic_light/mode", currentMode);
  } else {
    firebaseReady = false;
    Serial.println("[FB] Auth timeout");
  }
}

// ─────────────────────────────────────────────────────────────
// START FIREBASE STREAM
// ─────────────────────────────────────────────────────────────
void startFirebaseStream() {
  if (!firebaseReady) return;

  if (!Firebase.RTDB.beginStream(&stream, "/traffic_light")) {
    Serial.printf("[FB] Stream error: %s\n", stream.errorReason().c_str());
    streamStarted = false;
  } else {
    Firebase.RTDB.setStreamCallback(&stream, streamCallback, streamTimeoutCallback);
    Serial.println("[FB] Stream listener started");
    streamStarted = true;
  }
}

// ─────────────────────────────────────────────────────────────
// SETUP
// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\n╔══════════════════════════╗");
  Serial.println("║  TrafficOS v1.1  ESP32   ║");
  Serial.println("╚══════════════════════════╝");

  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_YELLOW, OUTPUT);
  pinMode(PIN_GREEN, OUTPUT);

  allOff();

  // Startup test blink
  for (int i = 0; i < 2; i++) {
    digitalWrite(PIN_RED, HIGH); delay(200); digitalWrite(PIN_RED, LOW); delay(100);
    digitalWrite(PIN_YELLOW, HIGH); delay(200); digitalWrite(PIN_YELLOW, LOW); delay(100);
    digitalWrite(PIN_GREEN, HIGH); delay(200); digitalWrite(PIN_GREEN, LOW); delay(100);
  }

  connectWiFi();
  initFirebase();

  applyLight(currentState);
  autoTimer = millis();
  currentDur = durationOf(currentState);

  startFirebaseStream();
}

// ─────────────────────────────────────────────────────────────
// LOOP
// ─────────────────────────────────────────────────────────────
void loop() {
  // Reconnect WiFi if disconnected
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] Lost connection. Reconnecting...");
    connectWiFi();
  }

  // If Firebase was not ready before, retry
  if (!firebaseReady && WiFi.status() == WL_CONNECTED) {
    Serial.println("[FB] Retrying Firebase init...");
    initFirebase();
    if (firebaseReady && !streamStarted) {
      startFirebaseStream();
    }
  }

  // Restart stream if needed
  if (firebaseReady && !streamStarted) {
    startFirebaseStream();
  }

  // AUTO mode sequence
  if (firebaseReady && currentMode == "auto") {
    if (millis() - autoTimer >= currentDur) {
      currentState = nextState(currentState);
      currentDur = durationOf(currentState);
      autoTimer = millis();

      applyLight(currentState);
      writeStateToFirebase(currentState, "auto");

      Serial.printf("[AUTO] → %s (%lu ms)\n", currentState.c_str(), currentDur);
    }
  }

  // Heartbeat every 30 seconds
  static unsigned long heartbeat = 0;
  if (firebaseReady && millis() - heartbeat > 30000) {
    heartbeat = millis();

    if (Firebase.RTDB.setInt(&fbdo, "/traffic_light/heartbeat", millis() / 1000)) {
      Serial.printf("[HB] Uptime %lus | State: %s | Mode: %s\n",
                    millis() / 1000,
                    currentState.c_str(),
                    currentMode.c_str());
    } else {
      Serial.printf("[HB] Failed: %s\n", fbdo.errorReason().c_str());
    }
  }

  delay(100);
}