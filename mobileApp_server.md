
Designing your **mobile app as the supervisory dashboard** and giving the **ESP32 an autonomous, self-updating offline model** is the gold standard for industrial IoT.

Here is the complete architectural guide on how to build this.

---

### **Part 1: The Mobile App Workflow**

Instead of building a complex cloud frontend from scratch, a mobile app (built with **Flutter** or **React Native / Expo**) connected directly to **Supabase** gives you full control right from your pocket.

```
 [ ESP8266 Sensors ] ───> [ Supabase DB ] 
                                ▲
                                │ (Realtime Sync & Edge Functions)
                                ▼
                       [ Mobile App ] ───> Calls Gemini 1.5/2.0 Flash
                                │            • Generates Optimal 24h Schedule
                                │            • Computes Offline Parameters
                                ▼
                       [ Approves & Pushes ]
                                │
                                ▼
 [ ESP32 Actuators ] <── Receives Local Config & Rules
```

#### **What the Mobile App Does:**

1. **At-a-Glance Monitoring:** Listens to Supabase via WebSockets (`supabase_flutter` realtime channel) to render live gauges for tent temp, humidity, CO2, and outside weather.
2. **Growth Stage & Variety Switcher:** When you switch from *Incubation* to *Pinning* or *Fruiting*, the app loads that species' optimal curves.
3. **The "Generate Optimal Schedule" Button:**
   * The app calls a **Supabase Edge Function** that fetches the last 48 hours of weather patterns, tent sensor dynamics, and your hardware calibration factors.
   * It prompts Gemini: *"Given outside air reaches 32°C between 12:00–15:00, generate a 24-hour hourly schedule for fan duty cycles, Peltier cooling offsets, and target humidity to minimize heat spikes while keeping CO2 under 750 ppm."*
   * Gemini returns a clean 24-hour lookup schedule. You review it on the screen and tap **"Apply to Farm."**
4. **Manual Hardware Override:** Dedicated toggle buttons and sliders that bypass all automation when you need to mist manually or air out the chamber for harvesting.

> **Crucial Security Tip:** Do not put your Gemini API key inside the mobile app code. Have the mobile app trigger a **Supabase Edge Function**, which holds the Gemini key safely in environment variables.

---

### **Part 2: The Offline "Autonomous Brain" for the ESP32**

To survive internet downtime, you do not need a bloated deep neural network on the ESP32. What you need is an **adaptive mathematical model or TinyML decision tree** that the cloud optimizes and flashes to the ESP32's local memory.

#### **What Algorithm is Best for Offline ESP32 Control?**

| Method                                                              | How It Works                                                                                                             | Size / Memory         | Why It’s Great                                                                                                                |
| :------------------------------------------------------------------ | :----------------------------------------------------------------------------------------------------------------------- | :-------------------- | :----------------------------------------------------------------------------------------------------------------------------- |
| **1. Dynamic 24-Hour Schedule Matrix (Simplest & Best)**      | An array of 24 hourly targets (Fan runtimes, target humidity, cooling power).                                            | **< 1 KB**      | 100% reliable. The ESP32 simply reads its internal clock and runs the schedule regardless of Wi-Fi.                            |
| **2. TinyML Decision Tree / Random Forest (via `emlearn`)** | The cloud trains a decision tree classifier in Python/scikit-learn on past sensor trends and converts it to pure C code. | **< 5 KB**      | Handles non-linear decisions (e.g., *"If outside temp is high AND humidity is low, pulse fan for only 15s instead of 40s"*). |
| **3. PID Control with Dynamic AI Gains**                      | Standard PID loop for humidity/cooling, where the AI tunes the $K_p, K_i, K_d$ constants.                              | **A few bytes** | Smooth, continuous PWM control for the Peltier and ultrasonic mist maker without oscillations.                                 |

---

### **Part 3: The Complete Pipeline: Cloud-Trained $\rightarrow$ Edge-Deployed**

Here is the exact lifecycle of how your system updates its offline intelligence:

```
[ Step 1: Online Analysis ]
  • While connected, the system records how the tent responds to heat, mist, and air.
  • The AI analyzes yesterday's performance and calculates updated calibration factors 
    and a resilient 24-hour setpoint table.

[ Step 2: Push to ESP32 Flash ]
  • Supabase pushes this updated configuration JSON down to the ESP32.
  • The ESP32 saves this directly into its Non-Volatile Storage (NVS / `Preferences.h`).

[ Step 3: Internet Drops (Fail-Safe Trigger) ]
  • The ESP32 sends a ping to Supabase every 60 seconds.
  • If 3 consecutive pings fail (3 minutes of network downtime), the ESP32 blinks an 
    indicator LED and activates:
    ===> "OFFLINE AUTONOMOUS MODE" <===

[ Step 4: Autonomous Execution ]
  • The ESP32 runs the locally stored 24h matrix and local sensor safety loops.
  • It buffers its own sensor readings locally to its 4MB flash (LittleFS).

[ Step 5: Internet Restored ]
  • As soon as Wi-Fi reconnects, the ESP32 uploads its buffered offline logs back to 
    Supabase so your historical data has zero gaps!
```

---

### **Part 4: How the ESP32 Implements This in Firmware (C++ Snippet)**

You can implement this fail-safe mechanism directly inside your ESP32's Arduino sketch using the native `Preferences` library (to write to non-volatile flash) and a fallback check:

```cpp
#include <WiFi.h>
#include <Preferences.h>

Preferences prefs;

// Local Offline Fallback Parameters
struct OfflineConfig {
  float target_humidity;
  int max_co2_ppm;
  int base_fan_duration_sec;
  int peltier_max_pwm;
} currentConfig;

unsigned long lastCloudHeartbeat = 0;
bool isOfflineMode = false;

void setup() {
  // 1. Initialize Non-Volatile Storage (NVS)
  prefs.begin("farm_config", false);
  
  // 2. Load the last known AI-optimized parameters from flash
  currentConfig.target_humidity = prefs.getFloat("hum_target", 90.0);
  currentConfig.max_co2_ppm = prefs.getInt("co2_max", 750);
  currentConfig.base_fan_duration_sec = prefs.getInt("fan_time", 25);
  currentConfig.peltier_max_pwm = prefs.getInt("peltier_pwm", 75);
}

void loop() {
  // Check if we lost connection to the cloud for more than 3 minutes
  if (WiFi.status() != WL_CONNECTED || (millis() - lastCloudHeartbeat > 180000)) {
    if (!isOfflineMode) {
      isOfflineMode = true;
      Serial.println("[WARNING] Internet Down! Activating Local Offline Brain.");
    }
    runAutonomousFailsafe();
  } else {
    isOfflineMode = false;
    // Normal online operation: listen for cloud commands via Supabase WebSocket
  }
}

// Autonomous control using local sensors and stored AI parameters
void runAutonomousFailsafe() {
  float currentHum = readInternalHumidity();
  int currentCO2 = readInternalCO2();

  // Local rule 1: Humidity preservation
  if (currentHum < currentConfig.target_humidity - 2.0) {
    setHumidifierPWM(80);
  } else {
    setHumidifierPWM(0);
  }

  // Local rule 2: CO2 mitigation without freezing/drying the tent
  if (currentCO2 > currentConfig.max_co2_ppm) {
    runExhaustFan(currentConfig.base_fan_duration_sec);
  }
}

// When the mobile app sends a new schedule over Supabase:
void onNewConfigReceived(float newHum, int newCO2, int newFanTime) {
  // Update live variables
  currentConfig.target_humidity = newHum;
  currentConfig.max_co2_ppm = newCO2;
  currentConfig.base_fan_duration_sec = newFanTime;

  // Save to persistent flash so it survives reboots and power cuts
  prefs.putFloat("hum_target", newHum);
  prefs.putInt("co2_max", newCO2);
  prefs.putInt("fan_time", newFanTime);
  lastCloudHeartbeat = millis();
}
```

---

### **Summary of the Strategy**

1. **Build the Mobile App:** Use Flutter or React Native to talk to Supabase. Keep the UI focused on viewing real-time sensor graphs, generating daily optimal schedules via Gemini, and hitting manual overrides.
2. **Postpone the Seer (Camera):** A smart decision for version 1. Nailing environmental stability (temperature, humidity, CO2) is 90% of the battle in mycology.
3. **Edge Resilience:** Store the AI's latest schedule and threshold matrix directly into the ESP32's **Non-Volatile Storage (NVS)**. If the internet dies, your mushrooms remain protected by a locally running autonomous fail-safe.
