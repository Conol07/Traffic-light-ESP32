# 🚦 TrafficOS — Complete IoT Traffic Light System Setup Guide

## 📦 What's Included

| File | Description |
|------|-------------|
| `traffic_dashboard.html` | Live web dashboard (open in browser) |
| `traffic_light_esp32.ino` | ESP32 Arduino firmware |
| `SETUP_GUIDE.md` | This guide |

---

## 🔧 Hardware Requirements

| Component | Quantity | Notes |
|-----------|----------|-------|
| ESP32 Dev Board | 1 | Any standard 38-pin ESP32 |
| Red LED (5mm) | 1 | Standard through-hole |
| Yellow LED (5mm) | 1 | |
| Green LED (5mm) | 1 | |
| 330Ω Resistors | 3 | One per LED |
| Breadboard | 1 | Half-size or full |
| Jumper Wires | ~10 | Male-to-male |
| USB Cable | 1 | For programming |

---

## 🔌 Wiring Diagram

```
ESP32                    Breadboard
─────                    ──────────

GPIO 25 ──── 330Ω ──── [RED LED Anode(+)]    ──── GND
GPIO 26 ──── 330Ω ──── [YELLOW LED Anode(+)] ──── GND
GPIO 27 ──── 330Ω ──── [GREEN LED Anode(+)]  ──── GND
GND     ──────────────────────────────────────────

  ┌─────────────────────────────────────────────────┐
  │  ESP32 Dev Board (Top View)                     │
  │                                                 │
  │  [3V3] [GND] [GPIO15] ... [GPIO25]─→ RED        │
  │  [EN]  [GND] [GPIO02] ... [GPIO26]─→ YELLOW     │
  │  [SVP] [GND] [GPIO04] ... [GPIO27]─→ GREEN      │
  │                                                 │
  └─────────────────────────────────────────────────┘
```

**Resistor Calculation:**
- Supply: 3.3V (ESP32 GPIO)
- LED forward voltage: ~2.0V (red/yellow), ~2.1V (green)
- R = (3.3V - 2.0V) / 0.02A = 65Ω → Use **330Ω** for safety

---

## 🔥 Firebase Setup

### Step 1 — Create Firebase Project
1. Go to [https://console.firebase.google.com](https://console.firebase.google.com)
2. Click **"Add Project"** → name it (e.g. `trafficos`)
3. Disable Google Analytics (optional) → **Create Project**

### Step 2 — Enable Realtime Database
1. In left sidebar: **Build → Realtime Database**
2. Click **"Create Database"**
3. Choose location (pick closest to you)
4. Start in **test mode** (allows read/write without auth)
5. Click **Enable**

### Step 3 — Set Database Rules (Test Mode)
```json
{
  "rules": {
    ".read": true,
    ".write": true
  }
}
```
> ⚠️ For production, add proper authentication rules!

### Step 4 — Get Your Config Keys
1. Project Settings (gear icon) → **General**
2. Scroll to **"Your apps"** → click `</>` (Web app)
3. Register app name → copy the `firebaseConfig` object:

```javascript
const firebaseConfig = {
  apiKey: "AIzaSy...",
  authDomain: "trafficos.firebaseapp.com",
  databaseURL: "https://trafficos-default-rtdb.firebaseio.com",
  projectId: "trafficos",
  storageBucket: "trafficos.appspot.com",
  messagingSenderId: "123456789",
  appId: "1:123456789:web:abc123"
};
```

### Step 5 — Initial Database Structure
In Firebase Console → Realtime Database, add this JSON:
```json
{
  "traffic_light": {
    "state": "red",
    "mode": "auto",
    "heartbeat": 0
  }
}
```

---

## 💻 Web Dashboard Setup

1. Open `traffic_dashboard.html` in a text editor
2. Find this section near the top:
```javascript
const firebaseConfig = {
  apiKey: "YOUR_API_KEY",           // ← Replace
  authDomain: "YOUR_PROJECT...",    // ← Replace
  databaseURL: "https://...",       // ← Replace
  ...
};
```
3. Replace all `YOUR_*` placeholders with your actual Firebase config values
4. Open the file in any modern web browser
5. You should see "FIREBASE CONNECTED" in the top-right corner

---

## ⚙️ ESP32 Firmware Setup

### Install Arduino IDE
Download from [https://www.arduino.cc/en/software](https://www.arduino.cc/en/software)

### Add ESP32 Board Support
1. File → Preferences → Additional Board URLs:
```
https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
```
2. Tools → Board Manager → search "esp32" → Install **"esp32 by Espressif Systems"**

### Install Required Libraries
Go to **Sketch → Include Library → Manage Libraries**, install:
- `Firebase ESP Client` by Mobizt (v4.x)
- `ArduinoJson` by Benoit Blanchon (v6.x)

### Configure the Sketch
Open `traffic_light_esp32.ino` and update these lines:
```cpp
#define WIFI_SSID    "YOUR_WIFI_SSID"       // Your WiFi network name
#define WIFI_PASS    "YOUR_WIFI_PASSWORD"    // Your WiFi password
#define API_KEY      "AIzaSy..."             // Firebase API key
#define DATABASE_URL "https://trafficos-default-rtdb.firebaseio.com"
```

### Upload to ESP32
1. **Tools → Board → ESP32 Arduino → ESP32 Dev Module**
2. **Tools → Port** → select your ESP32's COM port
3. Click **Upload** (→)
4. Open **Serial Monitor** (115200 baud) to see debug output

### Expected Serial Output
```
╔══════════════════════════╗
║  TrafficOS v1.0  ESP32   ║
╚══════════════════════════╝
[WiFi] Connecting to MyNetwork....
[WiFi] Connected! IP: 192.168.1.42
[FB] Authenticating......
[FB] Ready!
[LED] → red
[FB] Stream listener started
[AUTO] → green (10000 ms)
[AUTO] → yellow (3000 ms)
[AUTO] → red (10000 ms)
```

---

## 🎮 How to Use

| Action | Result |
|--------|--------|
| Dashboard loads | Firebase syncs, ESP32 LEDs follow |
| Click **AUTO** mode | Lights cycle automatically: Red→Green→Yellow→Red |
| Click **MANUAL** mode | Auto stops; use RED/YELLOW/GREEN buttons |
| Press RED button (manual) | Firebase updates → ESP32 turns on red LED |
| ESP32 restarts | Reads Firebase state, resumes correctly |

---

## 🔄 Data Flow

```
[Web Dashboard]
      │
      │ Firebase SDK (WebSocket)
      ▼
[Firebase Realtime DB]
  traffic_light/
    state: "green"
    mode: "auto"
      │
      │ Firebase stream (HTTP/2)
      ▼
[ESP32 Firmware]
      │
      │ digitalWrite()
      ▼
[Physical LEDs]
  🔴 PIN 25
  🟡 PIN 26
  🟢 PIN 27
```

---

## 🐛 Troubleshooting

| Problem | Solution |
|---------|----------|
| Dashboard shows "CONNECTION ERROR" | Check firebaseConfig values; open browser console for details |
| ESP32 won't connect to WiFi | Verify SSID/password; ensure 2.4GHz band (ESP32 doesn't support 5GHz) |
| Firebase auth fails | Check API_KEY; ensure database rules allow read/write |
| LEDs not lighting | Check wiring polarity; verify resistor values; test GPIO with simple blink sketch |
| Stream not receiving | Check DATABASE_URL format (must end with `/`-free path) |
| Compilation errors | Ensure Firebase ESP Client v4.x and ArduinoJson v6.x are installed |

---

## 🚀 Optional Enhancements

### Add Pedestrian Button (Hardware)
```cpp
#define BTN_PIN 34  // Use INPUT-only GPIO
pinMode(BTN_PIN, INPUT_PULLUP);
// In loop():
if (digitalRead(BTN_PIN) == LOW) {
  Firebase.RTDB.setString(&fbdo, "/traffic_light/state", "red");
}
```

### Multi-Intersection (2 Traffic Lights)
In Firebase, duplicate the structure:
```json
{
  "intersection_A": { "state": "red", "mode": "auto" },
  "intersection_B": { "state": "green", "mode": "auto" }
}
```
Use two ESP32 boards listening to different paths.

### Secure Your Database
Replace test rules with:
```json
{
  "rules": {
    "traffic_light": {
      ".read": "auth != null",
      ".write": "auth != null"
    }
  }
}
```
Then enable **Anonymous Authentication** in Firebase Console → Authentication.

---

## 📐 Pin Reference Card

```
┌─────────────────────────────────┐
│  TRAFFICOS — ESP32 PIN MAP      │
├─────────┬────────────────────────┤
│ GPIO 25 │ RED LED (via 330Ω)    │
│ GPIO 26 │ YELLOW LED (via 330Ω) │
│ GPIO 27 │ GREEN LED (via 330Ω)  │
│ GND     │ Common ground         │
│ 3V3     │ Power (do not use     │
│         │ for LEDs directly)    │
└─────────┴────────────────────────┘
```

---

*TrafficOS v1.0 — Built for ESP32 + Firebase RTDB*
