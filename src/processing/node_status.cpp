#include "node_status.h"
#include <ArduinoJson.h>
#include "sensor_data.h"   // MAX relay count lives in relay_command.h
#include "relay_command.h"

namespace NodeStatus {

// --- Sensor node (mr_farm) ---
static unsigned long sensorLastSeen = 0;
static bool sensorLwtConnected = true;   // optimistic until an LWT says otherwise

// --- Actuator node (swor) ---
static unsigned long actuatorLastSeen = 0;

// --- Relay states (bit i = relay i) ---
static bool relayState[MAX_RELAYS] = {false};

// --- Fans (index 0 = fan1, 1 = fan2) ---
static int fanTarget[2] = {0, 0};
static int fanRpm[2] = {0, 0};

// --- Per-relay periodic schedules ---
static bool schedEnabled[MAX_RELAYS] = {false};
static bool schedPhaseOn[MAX_RELAYS] = {false};
static uint32_t schedOnMin[MAX_RELAYS] = {0};
static uint32_t schedOffMin[MAX_RELAYS] = {0};
static uint8_t schedFan[MAX_RELAYS] = {0};
static uint8_t schedSpeed[MAX_RELAYS] = {0};

void markSensorSeen() {
    sensorLastSeen = millis();
    sensorLwtConnected = true;
}

void setSensorLwt(bool connected) {
    sensorLwtConnected = connected;
    Serial.printf("📡 Sensor node LWT: %s\n", connected ? "connected" : "DISCONNECTED");
}

void markActuatorSeen() {
    actuatorLastSeen = millis();
}

void setRelay(uint8_t relayIndex, bool on) {
    if (relayIndex < MAX_RELAYS) {
        relayState[relayIndex] = on;
    }
    markActuatorSeen();
}

void setFan(uint8_t fanIndex, int targetPercent, int rpm) {
    if (fanIndex == 1 || fanIndex == 2) {
        fanTarget[fanIndex - 1] = targetPercent;
        fanRpm[fanIndex - 1] = rpm;
    }
    markActuatorSeen();
}

bool setSchedulesFromJson(const char* payload) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
        Serial.printf("❌ Failed to parse schedule status JSON: %s\n", error.c_str());
        return false;
    }

    JsonArray arr = doc["schedules"].as<JsonArray>();
    if (arr.isNull()) {
        return false;
    }

    for (JsonObject s : arr) {
        uint8_t idx = s["relay"] | 255;
        if (idx >= MAX_RELAYS) continue;
        schedEnabled[idx] = s["enabled"] | false;
        schedOnMin[idx]  = s["on_min"] | 0;
        schedOffMin[idx] = s["off_min"] | 0;
        schedFan[idx]    = s["fan"] | 0;
        schedSpeed[idx]  = s["speed"] | 0;
        schedPhaseOn[idx] = (s["phase"] | String("off")) == String("on");
    }
    markActuatorSeen();
    return true;
}

bool isSensorOnline() {
    return sensorLwtConnected &&
           sensorLastSeen != 0 &&
           (millis() - sensorLastSeen < SENSOR_TIMEOUT_MS);
}

bool isActuatorOnline() {
    return actuatorLastSeen != 0 &&
           (millis() - actuatorLastSeen < ACTUATOR_TIMEOUT_MS);
}

bool isRelayOn(uint8_t relayIndex) {
    return relayIndex < MAX_RELAYS && relayState[relayIndex];
}

bool isScheduleActive(uint8_t relayIndex) {
    return relayIndex < MAX_RELAYS && schedEnabled[relayIndex];
}

bool isSchedulePhaseOn(uint8_t relayIndex) {
    return relayIndex < MAX_RELAYS && schedPhaseOn[relayIndex];
}

static uint8_t relayMask() {
    uint8_t mask = 0;
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        if (relayState[i]) mask |= (1 << i);
    }
    return mask;
}

static uint8_t schedActiveMask() {
    uint8_t mask = 0;
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        if (schedEnabled[i]) mask |= (1 << i);
    }
    return mask;
}

static uint8_t schedPhaseMask() {
    uint8_t mask = 0;
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        if (schedPhaseOn[i]) mask |= (1 << i);
    }
    return mask;
}

String csvHeaderFragment() {
    // Caller's base header has no trailing comma; we lead with one
    return String(",Sensor_Online,Actuator_Online,Relay_Mask"
                  ",Fan1_Target,Fan1_RPM,Fan2_Target,Fan2_RPM"
                  ",Sched_Active_Mask,Sched_Phase_Mask");
}

String csvRowFragment() {
    String row = ",";
    row += isSensorOnline() ? "1" : "0";
    row += ",";
    row += isActuatorOnline() ? "1" : "0";
    row += ",";
    row += String(relayMask());
    row += ",";
    row += String(fanTarget[0]);
    row += ",";
    row += String(fanRpm[0]);
    row += ",";
    row += String(fanTarget[1]);
    row += ",";
    row += String(fanRpm[1]);
    row += ",";
    row += String(schedActiveMask());
    row += ",";
    row += String(schedPhaseMask());
    return row;
}

int getFanTarget(uint8_t fanIndex) {
    if (fanIndex == 1 || fanIndex == 2) return fanTarget[fanIndex - 1];
    return 0;
}

int getFanRpm(uint8_t fanIndex) {
    if (fanIndex == 1 || fanIndex == 2) return fanRpm[fanIndex - 1];
    return 0;
}

String statusString() {
    String s = "=== Farm Node Status ===\n";
    s += "Sensor node : ";
    s += isSensorOnline() ? "ONLINE" : "OFFLINE";
    s += " (LWT: ";
    s += sensorLwtConnected ? "connected" : "disconnected";
    if (sensorLastSeen) {
        s += ", last data " + String((millis() - sensorLastSeen) / 1000) + "s ago";
    } else {
        s += ", no data yet";
    }
    s += ")\n";

    s += "Actuator node: ";
    s += isActuatorOnline() ? "ONLINE" : "OFFLINE";
    if (actuatorLastSeen) {
        s += " (last msg " + String((millis() - actuatorLastSeen) / 1000) + "s ago)";
    } else {
        s += " (no messages yet)";
    }
    s += "\n";

    s += "Relays: ";
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        s += String(i) + ":" + (relayState[i] ? "ON" : "off") + " ";
    }
    s += "\n";

    s += "Fans: fan1 " + String(fanTarget[0]) + "%/" + String(fanRpm[0]) + "rpm, ";
    s += "fan2 " + String(fanTarget[1]) + "%/" + String(fanRpm[1]) + "rpm\n";

    s += "Schedules:\n";
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        if (!schedEnabled[i]) continue;
        s += "  R" + String(i) + ": " + String(schedOnMin[i]) + "min ON / " +
             String(schedOffMin[i]) + "min OFF";
        if (schedFan[i] != 0) {
            s += " + fan" + String(schedFan[i] == 255 ? "s" : String(schedFan[i])) +
                 "@" + String(schedSpeed[i]) + "%";
        }
        s += " [" + String(schedPhaseOn[i] ? "ON phase" : "OFF phase") + "]\n";
    }
    if (schedActiveMask() == 0) {
        s += "  (none active)\n";
    }
    return s;
}

} // namespace NodeStatus
