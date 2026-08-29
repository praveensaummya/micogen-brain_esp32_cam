# ☁️ Cloud Architecture — "ESP32 is the Bridge" (Firebase-Only)

> **Single architecture, expanded.** The brain ESP32 (`brain_esp32_cam`) is the one and only
> cloud bridge for the mushroom farm. All telemetry, state, and commands flow between the farm's
> MQTT network (PicoMQTT broker) and Firebase Realtime Database — **no other cloud, no extra
> hardware, no VPS, no ESP8266 bridge required.**
>
> Farm nodes: **mr_farm_ccp** (sensor) · **brain_esp32_cam** (hub/broker/ESP32 bridge) · **swor_esp8266** (actuator).

---

## 1. The System You Already Have

| Role | Repo | Hardware | Does |
|------|------|----------|------|
| Sensor | `mr_farm_ccp` | ESP32 DevKit | Reads AHT21, DHT22, DS18B20, ENS160 (TVOC/eCO2/AQI), soil ADC, LDR; publishes JSON every 20 s |
| **Bridge/Hub** | `brain_esp32_cam` | ESP32 DevKit + microSD (+ unused camera) | Hosts farm Wi-Fi AP (`MushroomFarm_AP` 192.168.4.1), **PicoMQTT broker :1883**, CSV→SD, FTP, NTP master, scoring, relay/fan/schedule dispatch, node registry — **and now the Firebase bridge** |
| Actuator | `swor_esp8266` | NodeMCU + PCF8574 + RTC | 8 relays (active-LOW), 2 PWM fans + tacho RPM, NVS schedules, DS3231 RTC |

**LAN topology (unchanged):**

```
                     INTERNET
                         ▲
                 HOME ROUTER (STA uplink)
                         ▲
 ┌──────────────────────────────────────────────────────────────┐
 │ ② BRAIN  brain_esp32_cam   (this is the ONE bridge)          │
 │    softAP("MushroomFarm_AP") → 192.168.4.1                   │
 │    PicoMQTT broker :1883 · CSV→SD · FTP · NTP · scoring      │
 │    + Firebase uplink (HTTPS) ◄── NEW: the whole cloud story  │
 └───────────▲──────────────────────────────────▲───────────────┘
             │ Wi-Fi STA (joins brain AP)       │ Wi-Fi STA
 ┌───────────┴──────────────┐        ┌──────────┴──────────────┐
 │ ① SENSOR  mr_farm_ccp   │        │ ③ ACTUATOR swor_esp8266 │
 │ AHT21 DHT22 DS18B20     │        │ PCF8574: 8 relays (LOW)  │
 │ ENS160 soil ADC LDR LCD │        │ 2× PWM fans + tacho RPM  │
 └─────────────────────────┘        │ DS3231 RTC · schedules   │
                                    └─────────────────────────┘
```

**MQTT topics we will bridge to Firebase (prefix `mushroom_farm/`):**

| Topic | Direction | Payload / cadence |
|-------|-----------|-------------------|
| `sensors/data` | ① → ② | full JSON telemetry + epoch `timestamp`, every 20 s, QoS 1 |
| `sensors/status` | ① → ② | LWT retained `connected`/`disconnected` |
| `relays/control` | ② → ③ | `{relay_index, duration_ms, command}` ON/OFF/PULSE |
| `relays/status` | ③ → ② | `{relay_index, state, timestamp}` — confirmation (control loop closed) |
| `relays/schedule` · `relays/schedule/status` | ② ⇄ ③ | per-relay periodic on/off + fan speed; NVS-persisted |
| `fans/control` | ② → ③ | `{fan, speed}` |
| `fans/status` | ③ → ② | target % + RPM, every 10 s |
| `time/sync` · `time/request` · `time/stored` | ② ⇄ ③ | NTP push / RTC fallback |
---

## 2. The Architecture — Firebase-Only, Brain is the Bridge

### 2.1 Why this architecture (the decision)

- **Zero extra hardware.** The brain **already runs the broker** (sees every message without an MQTT client), **already has internet** via the STA uplink (it does NTP + FTP today), and has **~4× the RAM** of an ESP8266 — so TLS + JSON are comfortable.
- **Zero exposed devices.** Devices stay on the LAN; only the brain dials out over HTTPS. No port-forwarding, no FTP exposure, no VPS, no cloud-facing MQTT.
- **One code path to maintain.** The bridge code lives inside `brain_esp32_cam` — not spread across a Pi, a VM, and an ESP8266.
- **Fits 100% in Firebase's free quotas** → **$0/month** (details in §9).
- Other candidate paths were considered **and deliberately excluded** at this scale: a Node.js bridge on a Pi/VPS (needs always-on hardware you don't have), an ESP8266 bridge (extra device + RAM pain), HiveMQ+Firebase (free HiveMQ has no data integrations / no SLA and needs the same always-on compute), managed MQTT + Grafana/InfluxDB (retention caps, more moving parts). The ESP32-as-bridge is the minimal, lowest-cost design.

### 2.2 End-to-end picture

```
 farm LAN (MQTT)                      brain ESP32 (the bridge)                Firebase (cloud)
┌──────────────────┐   PicoMQTT   ┌──────────────────────────┐   HTTPS    ┌──────────────────────┐
│ mr_farm (sensor) │────────────▶ │ broker :1883             │───────────▶│ Realtime DB          │
│ swor_8266 (act.) │◀──────────── │  + Firebase-ESP-Client   │◀───────────│  farm/telemetry/*    │
└──────────────────┘              │    setJSON / pushJSON     │            │  farm/state/*        │
                                 │    poll farm/commands    │◀───────────│  farm/commands/{id}  │
                                 └────────────┬─────────────┘            │  farm/config/*       │
                                              │                          └──────────▲───────────┘
                                              │                                    │ read + write
                                              │                          ┌─────────┴──────────┐
                                              │                          │ DASHBOARD (Hosting) │
                                              │                          │  vanilla JS + SDK   │
                                              └─────────────────────────▶│  auth · onValue     │
                                                                         └────────────────────┘
```

**Closed loop:** sensor → MQTT → brain → RTDB → dashboard (live) ⟶ dashboard → RTDB `commands/{id}` → brain polls → MQTT `relays/control` → swor applies → swor confirms on `relays/status` → brain mirrors to RTDB `state/relays/{i}` → dashboard shows **ack**.

### 2.3 Which Firebase products, and why (minimal set)

| Product | Use | Free tier | Needed? |
|---------|-----|-----------|---------|
| **Realtime Database (RTDB)** | telemetry history, live state, command queue, config | 1 GB stored, 360 MB/day download (~10 GB/mo) | ✅ core |
| **Authentication** | email/password → `idToken` for the bridge **and** login for dashboard users | 50K MAU | ✅ core |
| **Hosting** | serve the dashboard web app | 10 GB/mo bandwidth, 5 GB storage | ✅ core (or use a local file / GitHub Pages instead) |
| **Cloud Storage** | camera snapshots (future) | 5 GB, 1 GB/day download | 🟡 later |
| **Cloud Messaging (FCM)** | push alerts to your phone | free notifications | 🟡 later |
| **Cloud Functions** | alerting logic (needs **Blaze** for outbound) | 2M invocations/mo free | 🟡 later |

**Decision: RTDB, not Firestore.** RTDB is *path + JSON*: `PUT/GET/DELETE /farm/telemetry.json`, bills storage+bandwidth only (no per-operation fee), and `Firebase-ESP-Client` speaks it directly with a tiny object API. Firestore only buys you rich queries/per-field rules — unnecessary at one farm, and it meters reads/writes/deletes.

### 2.4 Realtime Database data model (the contract)

| Path | Content (JSON) | Writer |
|------|----------------|--------|
| `farm/telemetry/{epoch}` | `{temp, hum, soil, ds18b20, tvoc, eco2, aqi, ldr, score, node, at}` | brain (every 20 s reading) |
| `farm/state/relays/{0..7}` | `{on: bool, at}` | brain (on `relays/status`) |
| `farm/state/fans` | `{fan1:{target,rpm}, fan2:{target,rpm}}` | brain (on `fans/status`) |
| `farm/state/nodes/{sensor,brain,actuator}` | `{online:bool, last_seen, rssi, uptime}` | brain (LWT + heartbeat) |
| `farm/commands/{pushId}` | `{target:"relays/control", payload:{...}}` | dashboard (deleted by brain after dispatch) |
| `farm/config/optimal` | `{temp_min,temp_max,hum_min,hum_max,soil_min,soil_max}` | both (dashboard sets, brain mirrors + persists to NVS) |
| `farm/config/schedules` | array of per-relay `{enabled,on_min,off_min,fan,speed}` | both (mirror of swor's NVS) |
| `farm/health` | `{uptime, heap, wifi_rssi, sd_free, last_ok}` | brain (heartbeat every 30–60 s) |

**Why `{epoch}` keys for telemetry:** unique per 20 s reading, natural ordering, dedupe on retry (PUT overwrites safely), and easy day-by-day housekeeping later.

## 3. Implementation on the Brain (expanded)

### 3.1 Add the library

`platformio.ini` → add `Firebase-ESP-Client` next to PicoMQTT:

```ini
lib_deps =
    mlesniew/PicoMQTT@^1.3.0
    mobizt/Firebase-ESP-Client@^4.4.18
```

### 3.2 Credentials (gitignored `include/secrets.h`)

Same pattern your repos already use for WiFi/MQTT secrets. Template in `secrets_template.h`:

```cpp
// include/secrets.h  (gitignored — copy from secrets_template.h)
#define FIREBASE_API_KEY     "AIza...your-web-api-key..."
#define FIREBASE_DB_URL      "https://your-farm-default-rtdb.firebaseio.com"
#define FIREBASE_USER_EMAIL  "iot-bridge@yourfarm.com"   // create in Firebase Auth
#define FIREBASE_USER_PASS   "a-strong-password"
```

> Firebase project setup (once): create the project → **Realtime Database** (start in test mode, lock down later — §6) → **Authentication → Sign-in method → Email/Password** → add the `iot-bridge@yourfarm.com` user → grab the **Web API key** from Project settings.

### 3.3 Init + auth (the library does all the TLS/token work)

```cpp
#include <Firebase_ESP_Client.h>
#include "secrets.h"

FirebaseData fbdo;    // one instance; give it a small response buffer
FirebaseAuth auth;
FirebaseConfig config;

void firebaseBegin() {
    config.api_key = FIREBASE_API_KEY;
    config.database_url = FIREBASE_DB_URL;
    auth.user.email = FIREBASE_USER_EMAIL;
    auth.user.password = FIREBASE_USER_PASS;

    Firebase.begin(&config, &auth);
    Firebase.reconnectWiFi(true);          // auto-rejoin if STA drops
    fbdo.setResponseSize(1024);            // keep heap cheap
    // fbdo.setBSSLBufferSize(1024, 1024); // only if you hit TLS memory issues
}
```

- Tokens are **signed in and refreshed internally** by the library (legacy token / idToken automatically). No hand-rolled Auth REST.
- `Firebase.reconnectWiFi(true)` keeps the uplink healthy — call it once; it reconnects automatically.
- **Order matters in `setup()`:** `FarmWiFi::init()` first, then `firebaseBegin()`. The broker can come before or after; nothing else changes.

### 3.4 Publish telemetry (the core write)

Call a small non-blocking function from wherever a new `sensors/data` message lands (`handleSensorData()` in `mqtt_broker_pico.cpp`), or from a queue drained in `loop()`:

```cpp
bool pushTelemetry(const sensor_data_t& d, float score) {
    if (!Firebase.ready()) return false;          // false until WiFi + token ready
    if (d.timestamp == 0) return false;           // skip un-timestamped rows

    FirebaseJson json;
    json.set("temp",  d.aht21_temperature);
    json.set("hum",   d.aht21_humidity);
    json.set("soil",  d.soil_moisture);
    json.set("ds18b20", d.ds18b20_temp);
    json.set("tvoc",  d.ens_tvoc);
    json.set("eco2",  d.ens_eco2);
    json.set("aqi",   d.ens_aqi);
    json.set("ldr",   d.ldr_light_percentage);
    json.set("score", score);
    json.set("node",  "sensor");
    json.set("at/.sv", "timestamp");              // server time, no NTP dependency

    String path = "/farm/telemetry/" + String(d.timestamp);
    return Firebase.RTDB.setJSON(&fbdo, path, &json);   // PUT; idempotent per epoch
}
```

- **`at/.sv = "timestamp"`** writes Firebase's server clock — you don't even need the sensor's NTP timestamp to be perfect for ordering.
- 3,600 of these a day ≤ ~1 MB/day write → ~30 MB/month stored (free tier: 1 GB → ~33 months of headroom at this size).
- If a PUT fails (Wi-Fi blip), just retry on the next `loop()`; the epoch key makes it safe to re-PUT.
### 3.5 Mirror live state (relays, fans, nodes)

State is small and overwrite-style — write it on change, at most ~1 write/sec combined:

```cpp
void syncRelayState(uint8_t idx, bool on) {
    if (!Firebase.ready()) return;
    FirebaseJson j; j.set("on", on); j.set("at/.sv", "timestamp");
    Firebase.RTDB.setJSON(&fbdo, "/farm/state/relays/" + String(idx), &j);
}

void syncFanState() {   // fan1/fan2 {target, rpm}
    if (!Firebase.ready()) return;
    FirebaseJson j;
    j.set("fan1/target", fanTarget1); j.set("fan1/rpm", rpm1);
    j.set("fan2/target", fanTarget2); j.set("fan2/rpm", rpm2);
    Firebase.RTDB.setJSON(&fbdo, "/farm/state/fans", &j);
}

void syncNodeState() {  // sensor/actuator online + brain heartbeat
    if (!Firebase.ready()) return;
    FirebaseJson j;
    j.set("sensor/online",   NodeStatus::isSensorOnline());
    j.set("actuator/online", NodeStatus::isActuatorOnline());
    j.set("brain/uptime",    millis() / 1000);
    j.set("brain/heap",      ESP.getFreeHeap());
    j.set("brain/rssi",      WiFi.RSSI());
    j.set("at/.sv",          "timestamp");
    Firebase.RTDB.setJSON(&fbdo, "/farm/state/nodes", &j);   // heartbeat every 30-60 s
}
```

These hook into the exact handlers that already exist on the brain:
`handleRelayStatus()` → `syncRelayState()` · `handleFanStatus()` → `syncFanState()` · `handleSensorStatus()`/`loop()` → `syncNodeState()`.

### 3.6 Commands: dashboard → farm (the way in)

The dashboard never talks to the farm directly — it only writes to `farm/commands/{pushId}`. The brain polls that path and converts to MQTT:

```cpp
void pollCloudCommands() {
    if (!Firebase.ready()) return;
    // 1) read the whole commands object (small, few keys)
    if (!Firebase.RTDB.getJSON(&fbdo, "/farm/commands")) return;

    for (each key K in the commands object) {          // iterate keys
        // 2) read the command
        Firebase.RTDB.getJSON(&fbdo, "/farm/commands/" + K);
        String target    = ...;   // e.g. "relays/control"
        FirebaseJson payload;     // from the fetched command node

        // 3) dispatch to the farm — same topics the serial CLI uses
        String jsonOut; payload.toString(jsonOut);
        mqtt.publish(("mushroom_farm/" + target).c_str(), jsonOut.c_str());

        // 4) delete so a reboot never re-fires a stale command
        Firebase.RTDB.deleteNode(&fbdo, "/farm/commands/" + K);
    }
}
```

**Key properties:** commands are at-most-once (delete after publish), survive reboots until deleted, and reuse `mqtt.publish(...)` on the *same* topics the serial CLI already targets — so `mr_farm` / `swor` need **zero firmware changes**. Poll every 3–5 s.

The **dashboard contract** for a command is just:

```json
{ "target": "relays/control",
  "payload": { "relay_index": 0, "command": 1, "duration_ms": 0 } }
```

`target` values supported today: `relays/control`, `fans/control`, `relays/schedule`, `config/optimal`.

### 3.7 Config round-trip (setpoints + schedules)

- **Growing setpoints:** dashboard writes `farm/config/optimal {temp_min..soil_max}` → brain polls it (same 3–5 s cadence) → `GrowingConfig::set(...)` (persists to NVS, scoring re-evaluates instantly) → brain mirrors via the existing `config/optimal/status` topic / RTDB read-back.
- **Relay schedules:** dashboard writes `farm/config/schedules` → brain publishes `relays/schedule` to swor → swor confirms on `relays/schedule/status` → brain re-mirrors to `farm/config/schedules` so everyone agrees.

### 3.8 Non-blocking loop design (critical — the brain is a broker)

Never block `loop()` on a socket write. Keep the cloud work in small timed slices:

```cpp
void cloudLoop() {
    static uint32_t lastState = 0, lastPoll = 0, lastHeart = 0;
    uint32_t now = millis();
    if (now - lastState > 1000   ) { flushThrottledState(); lastState = now; }
    if (now - lastPoll  > 3500   ) { pollCloudCommands();  lastPoll  = now; }
    if (now - lastHeart > 45000  ) { syncNodeState();      lastHeart = now; }
}
```

- Call `cloudLoop()` at the top of the main `loop()` (token renewal is handled inside the library).
- If a Wi-Fi outage queued several readings, upload them over a few passes — a small ring-buffer drains gradually instead of blocking.
- Add a watchdog: if the heap keeps dropping or the uplink can't reconnect, `ESP.restart()`.

### 3.9 Where exactly to hook into the existing brain code

| Existing code | Add |
|---------------|-----|
| `src/main.cpp` `setup()` — after `FarmWiFi::init()` | `firebaseBegin();` |
| `src/main.cpp` `loop()` — after `mqttBroker.update()` | `cloudLoop();` |
| `mqtt_broker_pico.cpp` `handleSensorData()` | enqueue / `pushTelemetry()` |
| `mqtt_broker_pico.cpp` `handleRelayStatus()` | `syncRelayState(idx, on)` |
| `mqtt_broker_pico.cpp` `handleFanStatus()` | `syncFanState()` |
| `mqtt_broker_pico.cpp` `handleRelayScheduleStatus()` | mirror schedules → RTDB |
| `mqtt_broker_pico.cpp` `handleSensorStatus()` | node liveness to RTDB |
| `publishRelayCommand()` / `publishFanCommand()` / schedule publisher | reused **as-is** by `pollCloudCommands()` |
| `GrowingConfig::set()` | reused when `farm/config/optimal` changes |

That's the entire integration surface — the sensor and actuator repos are untouched.

### 3.10 Memory / perf tuning

- Keep one `FirebaseData`; `setResponseSize(1024)`, payloads ≤ ~1 KB; `setBSSLBufferSize(1024, 2048)` ready if handshakes bite.
- Expected steady-state overhead: < 20 KB heap (brain has ~250–350 KB free at boot) — a single FreeRTOS task is **not** required at 1 write/20 s.
- `fbdo.setMaxRetry(3)` + `Firebase.ready()` gating handles outages; the library auto-reconnects TCP/TLS.

---

## 4. The Dashboard (Firebase Hosting + vanilla JS)

### 4.1 Easiest stack — no build step

One `index.html` + the Firebase **Compat** SDK from a CDN (vanilla JS, no npm/webpack):

```html
<script src="https://www.gstatic.com/firebasejs/9.23.0/firebase-app-compat.js"></script>
<script src="https://www.gstatic.com/firebasejs/9.23.0/firebase-database-compat.js"></script>
<script src="https://www.gstatic.com/firebasejs/9.23.0/firebase-auth-compat.js"></script>
<script>
  const app = firebase.initializeApp({
    apiKey: "AIza...",
    authDomain: "your-farm.firebaseapp.com",
    databaseURL: "https://your-farm-default-rtdb.firebaseio.com",
  });

  // live telemetry — the dashboard updates itself as the brain writes
  firebase.database().ref('farm/telemetry')
    .orderByKey().limitToLast(60)
    .on('value', snap => {
      const rows = Object.values(snap.val() || {});
      drawGauge('temp', rows[rows.length - 1]);   // your chart code
      drawHistory(rows);
    });

  // live state — relays, fans, node online/offline
  firebase.database().ref('farm/state').on('value', snap => renderState(snap.val()));
</script>
```

Login with Firebase Auth (email/password) or Google popup — a couple of lines with the Auth compat SDK.

### 4.2 Sending a command (relay on/off from a button)

```js
async function setRelay(idx, on) {
  await firebase.database().ref('farm/commands').push({
    target: 'relays/control',
    payload: { relay_index: idx, command: on ? 1 : 0, duration_ms: 0 },
  });
  // brain polls within ~3.5 s → swor applies → relays/status →
  // brain mirrors farm/state/relays/{idx} → your on('value') flips the button = ACK
}

async function setFanSpeed(fan, speedPct) {
  await firebase.database().ref('farm/commands').push({
    target: 'fans/control',
    payload: { fan, speed: speedPct },
  });
}
```

### 4.3 Views to build (all free reads)

| View | Data path | Notes |
|------|-----------|-------|
| **Live dashboard** | `farm/telemetry` `limitToLast(60)` | gauges + sparklines for temp/hum/soil/CO2 |
| **History** | `farm/telemetry` | day selector + client-side downsampling |
| **Actuators** | `farm/state/relays/*`, `farm/state/fans` + `farm/commands` | toggle buttons, fan sliders, ACK via state |
| **Schedules** | `farm/config/schedules` | 8 cards: on/off minutes, fan, enable |
| **Setpoints** | `farm/config/optimal` | sliders → push command `target:'config/optimal'` |
| **Farm health** | `farm/state/nodes`, `farm/health` | online/offline, RSSI, heap, SD space |
| **Alerts** | `farm/alerts` (Functions write) | feed + acknowledge |

**Deploy anywhere free:** Firebase Hosting (`firebase init hosting && firebase deploy`), or GitHub Pages / Cloudflare Pages — the SPA only needs the three compat scripts + your config.

---

## 5. Alerts & Notifications (optional, later)

### 5.1 Threshold alerts via Cloud Functions (needs Blaze — still ~$0)

`functions/index.js`: a Function triggers on each new telemetry node and pushes FCM / sends a webhook.

```js
const functions = require('firebase-functions');
const admin = require('firebase-admin');
admin.initializeApp();

exports.checkTelemetry = functions.database
  .ref('/farm/telemetry/{epoch}')
  .onWrite(async (change, ctx) => {
    const d = change.after.val();
    if (!d) return;
    const alerts = [];
    if (d.temp  > 26) alerts.push(`🌡 temp ${d.temp}°C`);
    if (d.hum   < 55) alerts.push(`💧 humidity ${d.hum}%`);
    if (d.soil  < 30) alerts.push(`🪴 soil ${d.soil}%`);
    if (!alerts.length) return;
    await admin.database().ref('farm/alerts').push({
      at: admin.database().ServerValue.TIMESTAMP,
      text: alerts.join(' · '), acked: false,
    });
    // optional FCM push (device token from your phone)
    if (d.fcmToken) await admin.messaging().send({ token: d.fcmToken, notification: { title:'Farm alert', body: alerts.join(' · ') } });
  });
```

- **Blaze** because Functions on Spark cannot make outbound calls; a Firebase Function here only talks to Firebase, though — even on Spark a Function that writes `farm/alerts` works; only *external* webhooks/Telegram need Blaze.
- Free quota: **2M invocations/month** — your 3,600 writes/day ≈ 110K/mo, well inside.

### 5.2 Cheapest no-Functions alternative

Put threshold checks **in the dashboard** (client-side) and/or **on the brain** (bridge publishes `farm/alerts`). Zero Functions, zero Blaze. You lose only "push to phone" — you keep on-site + in-dashboard alerts.

---

## 6. Security Rules

Start RTDB in **test mode**, then lock down with these rules (paste into Console → Realtime Database → Rules):

```json
{
  "rules": {
    "farm": {
      ".read": "auth != null",                 // any signed-in user (bridge + dashboard)
      ".write": "auth != null",
      "telemetry": {
        ".indexOn": "at",                      // for history queries
        "$epoch": { ".validate": "newData.hasChildren(['temp','at'])" }
      },
      "commands": {
        "$cmd": { ".write": "auth != null", ".validate": "newData.hasChildren(['target','payload'])" }
      }
    }
  }
}
```

Notes:
- The **bridge and the dashboard use the same Firebase project Auth**, so `auth != null` keeps it simple. If you ever want to limit what the dashboard can write, lock `commands` to a known dashboard `uid` and give the bridge its own `uid`.
- **Never put the Web API key or user password in the client dashboard source** — keep the bridge credentials only in the brain's gitignored `secrets.h`.

## 7. More data & controls this unlocks (beyond what you log today)

**Telemetry you can now surface from data the firmware already computes (no new sensors):**
- **Brain meta every heartbeat** — free heap, uptime, STA RSSI, SD free bytes, AP client count, NTP status, sensor-data-timeout counter. That's a health page for free.
- **AHT21 self-heating flag** — mr_farm already detects a >2°C rise; publish it as a `warn` field.
- **Invalid-data counter** — mr_farm tracks `invalidDataCount`; surface as a sensor-quality metric.
- **Fan RPM vs target** — detect a stalled/blocked fan (target > 0, RPM ≈ 0) and alert.
- **Raw soil ADC** — publish the raw value alongside the % for drift/recalibration insight.
- **Growing score breakdown** — the brain already computes `/100`; push it per reading.

**New sensors that fit this exact pipeline (add to mr_farm, they appear in the dashboard automatically):**
BH1750 (lux), BMP280 (pressure), water flow (YF-S201), INA219 (per-zone power/kWh), door reed switch, SHT31 (redundant canopy sensor). Each is one more field in `pushTelemetry()` and one more chart.

**Controls the dashboard now gives you (all reuse existing MQTT topics):**
Remote relay panel, remote fan speed, schedule editor (8 cards), growing-setpoint sliders, fleet health page — **zero changes on swor/mr_farm**.

---

## 8. Camera (the repo name finally pays off) — later

The brain has an OV2640 camera + microSD + FTP already; only the capture driver is missing. Once `esp_camera` is wired, upload frames with `Firebase-ESP-Client`:

```cpp
// byte* jpg from camera_fb_t
Firebase.Storage.upload(&fbdo, STORAGE_BUCKET_ID, FIREBASE_STORAGE_PATH,
                        mem_storage_type_flash, path.c_str(), "image/jpeg", cb);
```

- Dashboard = an `<img>` whose URL points at the Storage object (public-read rule on that folder, or signed URLs).
- On-demand capture command: dashboard writes `farm/commands/{id} {target:"system/commands", payload:{cmd:"capture"}}` — same polling path as relay commands.
- Free tier: 5 GB storage, 1 GB/day download — plenty for daily snapshots (~100 KB each).

---

## 9. Cost — $0/month, with real numbers

| Item | Usage at this farm | Free allowance |
|------|--------------------|----------------|
| RTDB **writes** | ~4,320 telemetry/day + ~2–3K state/commands | no per-op fee (RTDB bills storage + bandwidth) |
| RTDB **storage** | ~30 MB/month (≈ <80 B/reading) | 1 GB stored ≈ 33 months |
| RTDB **downloads** | dashboard reads (`limitToLast(60)` + state) | 360 MB/day (~10 GB/mo) |
| Hosting | tiny SPA, a few users | 10 GB/mo transfer, 5 GB storage |
| Auth | 1 bridge + a few dashboard users | 50K MAU |
| Functions (Blaze, optional) | ~110K invoc/mo | 2M/mo |
| Storage (camera, later) | ~100 KB × daily | 5 GB, 1 GB/day |

**Blaze vs Spark:** Blaze unlocks Cloud Functions outbound (e.g. Telegram/webhooks) and has the same free quotas, still **$0 here**. Spark is fine if you use dashboard/brain-side alerts (§5.2).

**What would actually trigger a bill (you'd have to go out of your way):**
- >1 GB RTDB stored (≈ 3 years at current rate, or roughly ~100 KB/day camera at 5 GB)
- >10 GB/month of downloads (many users, or history heavy)
- Cloud Functions beyond 2M/mo (you'd need ~20× the write rate)
- FCM pushes are free; Cloud Storage only costs past 5 GB

---

## 10. Implementation Roadmap

1. **Day 1 — Telemetry up:** add lib + secrets, `firebaseBegin()` + `pushTelemetry()`, confirm rows appear in the RTDB console.
2. **Day 2 — State + commands:** `syncRelayState/FanState/NodeState`, `pollCloudCommands()`, and wire `relays/control` + `fans/control` round-trip.
3. **Week 1 — Dashboard MVP:** Hosting + index.html, login, live gauges, relay/fan toggles, setpoint sliders; test the full loop from phone.
4. **Week 2 — Config + schedules:** `farm/config/optimal` and `farm/config/schedules` round-trips; health view from `farm/state/nodes`.
5. **Week 3 — Alerts:** dashboard/brain checks first (§5.2), then Blaze + Functions + FCM if you want push (§5.1).
6. **Later — Camera, extra sensors, retention:** camera snapshots (§8), BH1750/BMP280/flow/power sensors (§7), and a periodic cleanup function to prune telemetry older than N months (keeps storage free forever).

---

## 11. Summary

- **One architecture, one bridge:** the brain ESP32 is the only device that talks to the cloud, using the `Firebase-ESP-Client` library + Realtime Database — no ESP8266, no VPS, no HiveMQ, no Node bridge.
- **Everything else is a mirror:** telemetry → `farm/telemetry/{epoch}`, state → `farm/state/*`, and commands flow back via `farm/commands/` polled by the brain and re-published on existing MQTT topics. swor and mr_farm firmware is untouched.
- **The dashboard is a vanilla-JS page** (Firebase compat SDK, no build step) that reads `farm/*` live and writes commands for relays, fans, schedules, and setpoints.
- **Cost: $0/month** — fully inside free quotas; Blaze only if/when you want outbound alerting.
- **Grows cheaply:** camera snapshots, extra sensors, and multi-farm later all reuse the same `farm/*` paths and the same brain bridge.

*Companion: `FINDINGS.md` for the code-level review and remediation checklist.*