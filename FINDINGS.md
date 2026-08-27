# 🔍 Architecture & Code Findings — Mushroom Farm System

> Cross-repo review of **mr_farm_ccp**, **brain_esp32_cam**, and **swor_esp8266**
> Reviewed on branch `firebase` @ `5bd60e6` — 2026-08-27

---

## 1. System Overview

Three PlatformIO projects form one IoT system for mushroom farm monitoring & control:

| Repo                              | Hardware                                                                                | Role                                                                                                                      |
| --------------------------------- | --------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| **mr_farm_ccp** (this repo) | ESP32 DevKit (`esp32dev`, `/dev/ttyUSB2`)                                           | **Sensor node** — reads all farm sensors, publishes JSON over MQTT every 20 s                                      |
| **brain_esp32_cam**         | ESP32 DevKit + SD_MMC + camera (camera unused in code),`/dev/ttyUSB0`                 | **Hub / "Brain"** — runs PicoMQTT broker (:1883), CSV logging on SD, FTP server, NTP time master, command dispatch |
| **swor_esp8266**            | NodeMCU ESP8266 (`nodemcuv2`, `/dev/ttyUSB1`) + PCF8574 + DS3231 RTC + 2× PWM fans | **Actuator node** — 8 relays (active LOW via PCF8574 @ 0x27), fan speed control, RTC time backup                   |

### History

- Originally **ESP-NOW** based with binary `sensor_data_t` packets.
- Commit `fe57bdc` (this repo, `firebase` branch) migrated sensor link to **PicoMQTT**.
- Later commits added fan control (`afa3b75` brain) and NTP→RTC time sync consolidation (`f301827`).

---

## 2. Data Flow *(verified against source on all three repos)*

**Topology fact-check:** the brain **hosts the farm Wi-Fi itself** — `mqtt_broker_pico.cpp`
runs `WiFi.mode(WIFI_AP_STA)` + `softAP("MushroomFarm_AP", "mushroom123")`, so the broker IP
`192.168.4.1` is simply the ESP32 softAP address. Both client nodes hardcode a join to that AP
(`WiFi.begin("MushroomFarm_AP", "mushroom123")`). The brain additionally runs STA to the home
router for internet/NTP. See issue #1 below for the fragile part of this design.

```
                              ┌──────────────────────────┐
                              │        INTERNET          │
                              └────────────┬─────────────┘
                                           │
                             ┌─────────────▼─────────────┐
                             │  HOME ROUTER              │
                             │  SSID: "Chandana_Fiber"   │
                             └─────────────▲─────────────┘
                                           │ STA  (uplink only: internet,
                                           │       NTP clock, FTP reachability)
┌──────────────────────────────────────────┴──────────────────────────────────┐
│ ② HUB / "BRAIN"   brain_esp32_cam · ESP32 DevKit + SD_MMC                   │
├─────────────────────────────────────────────────────────────────────────────┤
│ ★ HOSTS THE FARM NETWORK:                                                   │
│     WiFi.mode(WIFI_AP_STA) + softAP("MushroomFarm_AP") → 192.168.4.1        │
│  PicoMQTT broker .................... :1883                                 │
│  CSV logging → SD_MMC rotating files                                        │
│  FTP server ......................... :21  (PASV data port :50009)          │
│  NTP time master  (+ DS3231 RTC fallback via MQTT)                          │
│  Relay/fan command dispatch · growing-condition scoring                     │
│  Local override: serial CLI commands                                        │
└──────────▲───────────────────────────────────────────────────────▲──────────┘
           │                                                       │
           │ Wi-Fi STA                        Wi-Fi STA            │
           │ (joins brain's own AP)          (joins brain's own AP)│
           │                                                       │
┌──────────┴──────────────────────────────┐  ┌─────────────────────▼───────────┐
│ ① SENSOR NODE                          │  │ ③ ACTUATOR NODE                │
│ mr_farm_ccp · ESP32 DevKit              │  │ swor_esp8266 · NodeMCU          │
├─────────────────────────────────────────┤  ├─────────────────────────────────┤
│ AHT21 + DHT22 ......... I2C/GPIO2       │  │ PCF8574 → 8 relays . I2C 0x27,  │
│ DS18B20 ............... 1-Wire GPIO5    │  │   active LOW (D2=SDA, D1=SCL)   │
│ ENS160 TVOC/eCO2 ...... I2C 0x52/0x53   │  │ 2× PWM fans + tacho ..... D4-D7 │
│ Soil moisture ......... ADC GPIO36      │  │ DS3231 RTC ......... time backup│
│ LDR .................. ADC GPIO32 + DO  │  │ Non-blocking pulse timers       │
│ LCD 16×2 .............. I2C 0x27        │  │   (millis-based)                │
│ NOTE: no NTP configured → timestamps    │  │                                 │
│   fall back to uptime-millis ⚠️         │  │                                 │
└─────────────────────────────────────────┘  └─────────────────────────────────┘
```

**Message flows over MQTT (broker on the brain at `192.168.4.1:1883`, user `mushroom`):**

| #  | Path                     | Topic (`mushroom_farm/…`)              | Direction                                               | Cadence / Notes                                                                           |
| -- | ------------------------ | ----------------------------------------- | ------------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| F1 | Sensor telemetry         | `sensors/data`                          | ① → broker → log/scoring                             | every 20 s, JSON QoS 1. ⚠️`timestamp` is uptime-ms (sensor node never configures NTP) |
| F2 | Node heartbeat           | `sensors/status` (LWT, retained, QoS 1) | ① → broker                                            | connected/disconnected; auto-detects node death                                           |
| F3 | Relay commands           | `relays/control`                        | broker → ③                                            | on demand (serial CLI or`system/commands`)                                              |
| F4 | Relay confirmation       | `relays/status`                         | ③ → published only                                    | ⚠️**dead flow** — brain subscribes to nothing on this topic                      |
| F5 | Fan commands             | `fans/control`                          | broker → ③                                            | on demand                                                                                 |
| F6 | Fan telemetry            | `fans/status`                           | ③ → broker ✓ subscribed                              | every 10 s                                                                                |
| F7 | Time push                | `time/sync`                             | broker → ③ →**`rtc.adjust()` writes DS3231** | every 60 s while NTP synced                                                               |
| F8 | Time fallback round-trip | `time/request` → `time/stored`       | broker ⇄ ③                                            | when NTP fails; brain sets system clock from response                                     |

Broker subscriptions (complete list, `mqtt_broker_pico.cpp::initialize()`):
`sensors/data`, `system/commands`, `time/stored`, `fans/status` — anything else published is
broadcast-only with no consumer on the hub.

### MQTT Topic Map (prefix `mushroom_farm/`)

| Topic suffix                            | Publisher → Subscriber                 | Payload                                                          |
| --------------------------------------- | --------------------------------------- | ---------------------------------------------------------------- |
| `sensors/data`                        | mr_farm → brain                        | JSON: temp/hum ×2, soil, DS18B20, TVOC/eCO2/AQI, LDR, timestamp |
| `sensors/status`                      | mr_farm → brain (LWT, retained, QoS 1) | connected / disconnected                                         |
| `relays/control`                      | brain → swor                           | relay index 0–7 or 255 (all), CMD_ON/OFF/PULSE + duration ms    |
| `relays/status`                       | swor → broadcast                       | relay states (⚠️ brain does **not** subscribe)          |
| `fans/control`                        | brain → swor                           | fan index + PWM speed                                            |
| `fans/status`                         | swor → brain (every 10 s)              | fan speeds / tacho                                               |
| `time/sync`                           | brain → swor                           | unix_time pushed from NTP (every 60 s while synced)              |
| `time/request`                        | brain → swor                           | asks ESP8266 RTC when NTP fails                                  |
| `time/stored`                         | swor → brain                           | RTC fallback time (`unix_time` field)                          |
| `system/status` / `system/commands` | all ↔ all                              | health reports, remote commands                                  |

QoS: sensor data QoS 1, relay status QoS 0 (see `MQTT_SUBSCRIBE_QOS[]` in both repos' `mqtt_config.h`).

---

## 3. ⚠️ Issues Found

### Critical

1. **Wi-Fi mode race can tear down the farm AP.**
   The brain *does* host the network — `mqtt_broker_pico.cpp::initialize()` runs
   `WiFi.mode(WIFI_AP_STA)` + `WiFi.softAP("MushroomFarm_AP", "mushroom123")`, which is why the
   broker address `192.168.4.1` is simply the ESP32 softAP default. **However**, init order in
   `main.cpp::setup()` is fragile:

   1. `initMicroSDCard()` → calls `initWiFiForSDCard()` which does `WiFi.mode(WIFI_STA)` and blocks
      up to 30 s waiting for `"Chandana_Fiber"` — this happens **before** the AP exists, so any
      Wi-Fi-dependent early code stalls;
   2. broker init then starts the AP (good);
   3. `initWiFiAfterESPNOW()` calls the same STA routine a **second time** — if the router isn't
      reachable it can flip `WiFi.mode(WIFI_STA)` again and **destroy the softAP** that both client
      nodes depend on.

   Also note `getAPStatus()` reporting "AP: Disabled" doesn't reflect broker-managed AP state.
   **Fix:** centralize all Wi-Fi lifecycle in one module — start `WIFI_AP_STA` once at boot before
   anything else touches WiFi, and never downgrade the mode afterwards.
2. **Hard-coded secrets across all three repos.**
   Wi-Fi passwords and MQTT credentials (`farm123`) are committed in plaintext.
   mr_farm's README advertises `config_template.h` + gitignore practice, but `config.h` itself still
   carries real values; swor has no secrets handling at all.

### Moderate

3. **Duplicate project inside the brain repo:** `brain_esp32_cam/esp8266_suwo/` is an embedded copy of
   the swor ESP8266 firmware with its own `src/` + `include/`. Risk of divergent edits and PlatformIO
   confusion. Remove it or track as a git submodule.
4. **Dead ESP-NOW leftovers after migration:**

   - mr_farm: `ESP32_2_MAC` in `config.h`, `getWiFiChannel()` / `RECEIVER_SSID` in `main.cpp`,
     stale serial output ("ESPNOW: OK").
   - swor: `ESPNOW_MAX_PEERS`, `CONTROLLER_MAC_ARRAY` in `config.h`.
   - brain: `wifi_ap_config.h` (ESP-NOW-era defines); `src/README.md` references an
     `espnow_handler.cpp` that no longer exists.
5. **mr_farm publish path blocks:** the retry loop in `loop()` busy-spins calling
   `publishSensorData()` repeatedly without interleaving `mqttClient.update()` / reconnect
   handling; relies on wall-clock timeout instead of PicoMQTT result codes.
6. **Camera never used despite project name:** `brain_esp32_cam` contains no `esp_camera` include
   or init; SD_MMC runs in 1-bit mode (pins shared with camera buses — conflict risk if a camera
   is added later).

### Minor

7. **Duplicated constants across repos** requiring manual sync: validation ranges, optimal growing
   conditions, topic names, relay/fan structs.
8. **`MQTT_BROKER_IP "192.168.4.1"`** comment claims "will be set dynamically" but nothing sets it dynamically.
9. **Stale data structures:** `data_payload.h::SensorData` superseded by `sensor_data_t`; unused
   library includes remain in mr_farm flow.
10. **Time fallback chain** (NTP → DS3231 → millis()) can silently jump timestamps; consumers should
    treat millis-fallback values as relative, not absolute.

---

## 4. ✅ What's Good

- Clean module separation in the brain (`src/communication | storage | processing`) with per-directory
  headers and documented responsibilities.
- Sensible MQTT schema: LWT will message for offline detection, retained status, explicit QoS choices.
- Data validation on both ends (range checks duplicated sender-side and broker-side).
- Redundant time strategy (NTP primary, DS3231 backup via MQTT round-trip) is genuinely resilient.
- Active-LOW relay logic centralized behind `RELAY_ACTIVE_LOW`; pulse timers handled non-blocking
  with `millis()`.

---

## 5. ☁️ Cloud Plan (recommended next step)

Keep the local ESP32 broker as edge aggregator; add a bridge rather than making sensors internet-facing.

**Option A — Firebase (matches this branch):**
Node.js bridge service (`mqtt` client + `firebase-admin`) subscribes to LAN topics, writes each message
to a Firestore `telemetry` collection, maintains a `latest/farm` doc for instant app loads, and sends
FCM push alerts on threshold violations. Cloud-side commands written to Firestore get republished back
to `mushroom_farm/relays/control`, closing the control loop without exposing devices. Run under `pm2`
on a Raspberry Pi or cheap VPS.

**Option B — Managed MQTT:**
HiveMQ Cloud / EMQX Cloud free tier with Mosquitto LAN↔cloud bridging (bidirectional topic prefixes,
TLS on 8883) plus Node-RED for rules/alerts/dashboard. Least firmware change, fastest to stand up.

**Preconditions before scaling out:**

- Fix the Wi-Fi mode race on the brain so `MushroomFarm_AP` can never be torn down by STA
  reconnection logic (issue #1).
- Externalize all credentials (issue #2).
- TLS on any cloud hop — LAN MQTT credentials must never leave the network unencrypted.
- Remove the `esp8266_suwo/` duplicate (issue #3).

---

## 6. Recommended Action Checklist

- [ ] Brain: centralize Wi-Fi lifecycle — start `WIFI_AP_STA` + softAP once at boot; remove the
  duplicate `WiFi.mode(WIFI_STA)` calls in sd_card's STA routine so the AP is never downgraded
- [ ] Sensor node: add `configTime()` (NTP via brain's uplink) so `sensors/data` timestamps are real
  epoch values instead of uptime-millis
- [ ] Either subscribe to `relays/status` on the brain (relay confirmation logging) or drop the topic
- [ ] Move credentials to gitignored config / template files in all 3 repos
- [ ] Delete dead ESP-NOW code and the nested `esp8266_suwo/` project
- [ ] Fix mr_farm publish loop to interleave `mqttClient.update()` instead of busy-spinning
- [ ] Add cloud bridge (Firebase per branch intent) and dashboard app
- [ ] Unify shared constants into one synced header set across repos
