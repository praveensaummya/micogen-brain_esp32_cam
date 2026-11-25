#include "supabase.h"
#include "supabase_config.h"
#include "node_status.h"
#include "relay_command.h"
#include "mqtt_broker_pico.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <WiFi.h>

static WiFiClientSecure _tls;
static HTTPClient       _https;
extern PicoMQTTBroker   mqttBroker;

void SupabaseClient::begin() {
    _tls.setInsecure();
    _tls.setTimeout(30000);
    _lastPush = millis();
    _lastPoll = millis();
    for (int i = 0; i < 8; i++) _sched[i].valid = false;
}

void SupabaseClient::enqueue(const sensor_data_t& data) {
    if (_queue.size() < 64) {
        QueuedRow r;
        r.data = data;
        _queue.push_back(r);
    }
}

void SupabaseClient::maintain() {
    unsigned long now = millis();
    if (!_queue.empty() && (now - _lastPush >= SUPABASE_PUSH_INTERVAL_MS || _queue.size() >= SUPABASE_BATCH_MAX)) {
        bool ok = pushBatch();
        _lastPush = ok ? now : (now - SUPABASE_PUSH_INTERVAL_MS + 5000UL);
    }
    if (now - _lastPoll >= SUPABASE_POLL_INTERVAL_MS) {
        _lastPoll = now;
        pollRelaySchedules();
        pollDeviceState();
    }
}

bool SupabaseClient::flushNow() {
    if (_queue.empty()) return true;
    return pushBatch();
}

void SupabaseClient::onActuatorConnected() {
    if (!mqttBroker.isRunning()) return;
    for (int i = 0; i < 8; i++) {
        if (_sched[i].valid) {
            mqttBroker.publishRelaySchedule((uint8_t)i, _sched[i].enabled, (uint32_t)_sched[i].onMin,
                                          (uint32_t)_sched[i].offMin, (uint8_t)_sched[i].fanIdx, (uint8_t)_sched[i].speed);
        }
    }
    if (_lastRelayState >= 0) {
        for (uint8_t i = 0; i < 8; i++) {
            bool on = (_lastRelayState >> i) & 1;
            mqttBroker.publishRelayCommand(i, 0, on ? CMD_ON : CMD_OFF);
        }
    }
    if (_lastFanSpeed >= 0) {
        mqttBroker.publishFanCommand(255, (uint8_t)_lastFanSpeed);
    }
    Serial.println("📤 Re-applied cached schedules/state to (re)connected actuator");
}

String SupabaseClient::isoUtcFromEpoch(unsigned long epochSeconds) {
    if (epochSeconds == 0) {
        time_t t;
        time(&t);
        epochSeconds = (unsigned long)t;
    }
    time_t t = (time_t)epochSeconds;
    struct tm tm;
    gmtime_r(&t, &tm);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return String(buf);
}

bool SupabaseClient::pushBatch() {
    if (_queue.empty()) return true;
    if (WiFi.status() != WL_CONNECTED) return false;

    DynamicJsonDocument doc(32 * 1024);
    JsonArray arr = doc.to<JsonArray>();

    for (auto& q : _queue) {
        const sensor_data_t& d = q.data;
        JsonObject o = arr.createNestedObject();
        o["device_id"] = SUPABASE_DEVICE_ID;
        // Always stamp with the hub's wall-clock time so DB rows are sortable
        // and "last packet" reflects real time, regardless of the sensor's
        // own (possibly relative) timestamp.
        time_t t; time(&t);
        o["created_at"] = isoUtcFromEpoch((unsigned long)t);
        o["temp"] = d.aht21_temperature;
        o["humidity"] = d.aht21_humidity;
        o["aht21_valid"] = d.aht21_valid;
        o["dht22_temp"] = d.dht22_temperature;
        o["dht22_humidity"] = d.dht22_humidity;
        o["dht22_valid"] = d.dht22_valid;
        float range = SOIL_RAW_DRY - SOIL_RAW_WET;
        float soilPct = range > 0.0f ? (SOIL_RAW_DRY - d.soil_moisture_raw) / range * 100.0f : 0.0f;
        if (soilPct < 0.0f) soilPct = 0.0f;
        if (soilPct > 100.0f) soilPct = 100.0f;
        o["soil_moisture"] = soilPct;          // water content %
        o["soil_moisture_raw"] = d.soil_moisture_raw; // raw ADC for ML
        o["ds18b20_temp"] = d.ds18b20_temp;
        o["ens_tvoc"] = d.ens_tvoc;
        o["ens_eco2"] = d.ens_eco2;
        o["ens_aqi"] = d.ens_aqi;
        o["ldr_percent"] = d.ldr_light_percentage;
        o["ldr_raw"] = (int)d.ldr_raw_value;
        o["ldr_digital"] = 0;
        o["sensor_online"] = NodeStatus::isSensorOnline();
        o["actuator_online"] = NodeStatus::isActuatorOnline();

        uint8_t rmask = 0, amask = 0, pmask = 0;
        for (uint8_t i = 0; i < 8; i++) {
            if (NodeStatus::isRelayOn(i)) rmask |= (1 << i);
            if (NodeStatus::isScheduleActive(i)) amask |= (1 << i);
            if (NodeStatus::isSchedulePhaseOn(i)) pmask |= (1 << i);
        }
        o["relay_mask"] = rmask;
        o["fan1_target"] = NodeStatus::getFanTarget(1);
        o["fan1_rpm"] = NodeStatus::getFanRpm(1);
        o["fan2_target"] = NodeStatus::getFanTarget(2);
        o["fan2_rpm"] = NodeStatus::getFanRpm(2);
        o["sched_active_mask"] = amask;
        o["sched_phase_mask"] = pmask;
        o["status"] = d.status;
    }

    String body;
    serializeJson(doc, body);

    String url = String(SUPABASE_URL) + "/rest/v1/telemetry";
    _https.begin(_tls, url);
    _https.setTimeout(30000);
    _https.addHeader("Content-Type", "application/json");
    _https.addHeader("apikey", SUPABASE_ANON_KEY);
    _https.addHeader("Authorization", String("Bearer ") + SUPABASE_ANON_KEY);
    _https.addHeader("Prefer", "return=minimal");

    int code = _https.POST(body);
    _https.end();

    if (code >= 200 && code < 300) {
        _queue.clear();
        Serial.printf("✅ Supabase push OK: HTTP %d\n", code);
        return true;
    }
    Serial.printf("❌ Supabase push failed: HTTP %d\n", code);
    return false;
}

bool SupabaseClient::pollRelaySchedules() {
    if (WiFi.status() != WL_CONNECTED) return false;
    String url = String(SUPABASE_URL) + "/rest/v1/relay_schedules?device_id=eq." + String(SUPABASE_DEVICE_ID) + "&select=relay_idx,enabled,on_min,off_min,fan_idx,speed";
    _https.begin(_tls, url);
    _https.setTimeout(30000);
    _https.addHeader("apikey", SUPABASE_ANON_KEY);
    _https.addHeader("Authorization", String("Bearer ") + SUPABASE_ANON_KEY);

    int code = _https.GET();
    String body;
    if (code == 200) body = _https.getString();
    _https.end();

    if (code != 200) {
        Serial.printf("❌ Supabase schedule poll failed: HTTP %d\n", code);
        return false;
    }
    Serial.println("✅ Supabase schedule poll OK");

    DynamicJsonDocument doc(8 * 1024);
    if (deserializeJson(doc, body) != DeserializationError::Ok) return false;

    for (JsonObject o : doc.as<JsonArray>()) {
        int idx = o["relay_idx"] | -1;
        if (idx < 0 || idx > 7) continue;
        bool enabled = o["enabled"] | false;
        int onMin = o["on_min"] | 20;
        int offMin = o["off_min"] | 20;
        int fanIdx = o["fan_idx"] | 0;
        int speed = o["speed"] | 0;
        int startTime = o["start_time"].isNull() ? -1 : (int)(o["start_time"] | -1);
        int endTime = o["end_time"].isNull() ? -1 : (int)(o["end_time"] | -1);

        CachedSchedule& c = _sched[idx];
        bool changed = !c.valid || c.enabled != enabled || c.onMin != onMin ||
                       c.offMin != offMin || c.fanIdx != fanIdx || c.speed != speed ||
                       c.startTime != startTime || c.endTime != endTime;
        if (changed) {
            c.valid = true;
            c.enabled = enabled;
            c.onMin = onMin;
            c.offMin = offMin;
            c.fanIdx = fanIdx;
            c.speed = speed;
            c.startTime = startTime;
            c.endTime = endTime;
            if (mqttBroker.isRunning()) {
                mqttBroker.publishRelaySchedule((uint8_t)idx, enabled, (uint32_t)onMin, (uint32_t)offMin, (uint8_t)fanIdx, (uint8_t)speed, startTime, endTime);
                Serial.printf("📤 Supabase schedule applied: relay %d %s %d/%d start=%d end=%d\n", idx, enabled ? "ON" : "OFF", onMin, offMin, startTime, endTime);
                logReceivedCommand("supabase:relay_schedules", String("{\"relay\":") + idx + ",\"enabled\":" + (enabled?"true":"false") + ",\"on_min\":" + onMin + ",\"off_min\":" + offMin + ",\"start_time\":" + startTime + ",\"end_time\":" + endTime + "}");
            }
        }
    }
    return true;
}

bool SupabaseClient::pollDeviceState() {
    if (WiFi.status() != WL_CONNECTED) return false;
    String url = String(SUPABASE_URL) + "/rest/v1/devices?id=eq." + String(SUPABASE_DEVICE_ID) + "&select=relay_state,fan_speed";

    for (int attempt = 0; attempt < 2; attempt++) {
        _https.begin(_tls, url);
        _https.setTimeout(30000);
        _https.addHeader("apikey", SUPABASE_ANON_KEY);
        _https.addHeader("Authorization", String("Bearer ") + SUPABASE_ANON_KEY);

        int code = _https.GET();
        String body;
        if (code == 200) body = _https.getString();
        _https.end();

        if (code != 200) {
            Serial.printf("❌ Supabase device poll failed: HTTP %d (attempt %d)\n", code, attempt + 1);
            if (attempt == 0) delay(1000);
            continue;
        }
        Serial.println("✅ Supabase device poll OK");

        DynamicJsonDocument doc(2 * 1024);
        if (deserializeJson(doc, body) != DeserializationError::Ok) return false;
        if (doc.as<JsonArray>().size() == 0) return false;

        JsonObject o = doc[0].as<JsonObject>();
        int relayState = o["relay_state"] | -1;
        int fanSpeed = o["fan_speed"] | -1;

        Serial.printf("📥 DB device: relay_state=%d fan_speed=%d\n", relayState, fanSpeed);

        if (relayState >= 0 && relayState != _lastRelayState) {
            _lastRelayState = relayState;
            if (mqttBroker.isRunning()) {
                for (uint8_t i = 0; i < 8; i++) {
                    bool on = (relayState >> i) & 1;
                    mqttBroker.publishRelayCommand(i, 0, on ? CMD_ON : CMD_OFF);
                }
                Serial.printf("📤 Supabase relay_state applied: 0x%02X\n", relayState);
                logReceivedCommand("supabase:devices", String("{\"relay_state\":") + relayState + "}");
            }
        }
        if (fanSpeed >= 0 && fanSpeed != _lastFanSpeed) {
            _lastFanSpeed = fanSpeed;
            if (mqttBroker.isRunning()) {
                mqttBroker.publishFanCommand(255, (uint8_t)fanSpeed);
                Serial.printf("📤 Supabase fan_speed applied: %d%%\n", fanSpeed);
                logReceivedCommand("supabase:devices", String("{\"fan_speed\":") + fanSpeed + "}");
            }
        }
        return true;
    }
    return false;
}

#include "FS.h"
#include "SD_MMC.h"
#include <Preferences.h>

void logReceivedCommand(const String& source, const String& payload) {
    time_t now;
    time(&now);
    struct tm tm;
    gmtime_r(&now, &tm);
    char ts[32];
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%SZ", &tm);

    File f = SD_MMC.open("/command_log.csv", FILE_APPEND);
    if (f) {
        f.printf("%s,%s,%s\n", ts, source.c_str(), payload.c_str());
        f.close();
    }

    Preferences prefs;
    prefs.begin("cmdlog", false);
    prefs.putString("last_ts", ts);
    prefs.putString("last_src", source);
    prefs.putString("last_payload", payload);
    prefs.end();
}
