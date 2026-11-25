#ifndef MQTT_CONFIG_H
#define MQTT_CONFIG_H

#include <Arduino.h>
#include "secrets.h"   // WIFI_SSID, WIFI_PASSWORD, MQTT_BROKER_SSID/PASSWORD,
                       // MQTT_USERNAME, MQTT_PASSWORD - gitignored, see
                       // include/secrets_template.h for how to create it

// --- MQTT CONFIGURATION ---
// MQTT broker settings for the main ESP32
#define MQTT_BROKER_IP "192.168.4.1"  // Static softAP IP of this hub; assigned
                                      // by the ESP32 when softAP starts
                                      // (see wifi_manager) - not configurable
#define MQTT_BROKER_PORT 1883
#define MQTT_CLIENT_ID "mushroom_farm_main"

// --- NTP/TIME CONFIGURATION ---
// NTP/Time Configuration for SD card logging
#define NTP_SERVER "pool.ntp.org"           // NTP server for time sync
#define GMT_OFFSET 19800                    // GMT+5:30 for Sri Lanka (5.5 hours = 19800 seconds)
#define DAYLIGHT_OFFSET 0                   // No daylight saving time

// --- DATA PROCESSING CONFIGURATION ---
const unsigned long DATA_TIMEOUT_MS = 60000; // 1 minute timeout for no data
const unsigned long SERIAL_STATUS_INTERVAL = 30000; // Status update every 30 seconds

// --- SENSOR DATA VALIDATION RANGES ---
const float TEMP_MIN = -40.0;
const float TEMP_MAX = 85.0;
const float HUMIDITY_MIN = 0.0;
const float HUMIDITY_MAX = 100.0;
const float SOIL_MIN = 0.0;
const float SOIL_MAX = 100.0;
// Soil moisture raw ADC calibration for this sensor:
// 0   = fully wet (all water), 176 = fully dry (no water)
const float SOIL_RAW_WET = 0.0f;
const float SOIL_RAW_DRY = 176.0f;
// LDR: raw ADC value + farm-derived light % (the digital 0/1 field was
// removed from the pipeline)
const float LDR_LIGHT_MIN = 0.0;
const float LDR_LIGHT_MAX = 100.0;
const int LDR_RAW_MIN = 0;
const int LDR_RAW_MAX = 4095;

// --- OPTIMAL GROWING CONDITIONS ---
// Removed: setpoints are now configured from the dashboard over MQTT
// (mushroom_farm/config/optimal), persisted in the hub's NVS, and evaluated
// by data_processor via the growing_config module. Defaults: temp 18-24 C,
// humidity 60-80 %, soil 1600-2900 raw ADC (Soil Moisture v2 reports the
// uncalibrated 12-bit ADC value 0-4095; 0 = dry, 4095 = saturated).

// --- CONFIG TOPICS (dashboard <-> hub) ---
#define MQTT_TOPIC_CONFIG_OPTIMAL "mushroom_farm/config/optimal"
#define MQTT_TOPIC_CONFIG_OPTIMAL_STATUS "mushroom_farm/config/optimal/status"

// --- MQTT TOPIC DEFINITIONS ---
// Sensor data topics
#define MQTT_TOPIC_SENSORS_DATA "mushroom_farm/sensors/data"
#define MQTT_TOPIC_SENSORS_STATUS "mushroom_farm/sensors/status"

// Relay control topics
#define MQTT_TOPIC_RELAYS_CONTROL "mushroom_farm/relays/control"
#define MQTT_TOPIC_RELAYS_STATUS "mushroom_farm/relays/status"
#define MQTT_TOPIC_RELAYS_STATUS_FULL "mushroom_farm/relays/status/full"

// Relay periodic schedule topics (per-relay on/off cycling on the ESP8266,
// persisted to its NVS/EEPROM - e.g. fans 20 min ON/20 OFF, lighting 12 h ON/OFF)
#define MQTT_TOPIC_RELAYS_SCHEDULE "mushroom_farm/relays/schedule"
#define MQTT_TOPIC_RELAYS_SCHEDULE_STATUS "mushroom_farm/relays/schedule/status"

// Fan control topics (for ESP8266 fan controller)
#define MQTT_TOPIC_FAN_CONTROL "mushroom_farm/fans/control"
#define MQTT_TOPIC_FAN_STATUS "mushroom_farm/fans/status"

// Time sync topic
#define MQTT_TOPIC_TIME_SYNC "mushroom_farm/time/sync"
#define MQTT_TOPIC_TIME_REQUEST "mushroom_farm/time/request"
#define MQTT_TOPIC_TIME_CURRENT "mushroom_farm/time/current"
#define MQTT_TOPIC_TIME_STORED "mushroom_farm/time/stored"

// System topics
#define MQTT_TOPIC_SYSTEM_STATUS "mushroom_farm/system/status"
#define MQTT_TOPIC_SYSTEM_COMMANDS "mushroom_farm/system/commands"

// --- MQTT QoS LEVELS ---
#define MQTT_QOS_0 0  // At most once
#define MQTT_QOS_1 1  // At least once
#define MQTT_QOS_2 2  // Exactly once

// --- MQTT RETAIN FLAGS ---
#define MQTT_RETAIN_FALSE false
#define MQTT_RETAIN_TRUE true

// --- MQTT CONNECTION SETTINGS ---
#define MQTT_KEEPALIVE 60
#define MQTT_CLEAN_SESSION true
#define MQTT_RECONNECT_DELAY 5000  // 5 seconds

// --- MQTT MESSAGE TIMEOUT ---
#define MQTT_MESSAGE_TIMEOUT 10000  // 10 seconds

// --- MQTT CLIENT CONFIGURATION ---
#define MQTT_BUFFER_SIZE 512
#define MQTT_MAX_TOPIC_LENGTH 64
#define MQTT_MAX_PAYLOAD_LENGTH 256

// --- MQTT RETRY CONFIGURATION ---
#define MQTT_MAX_RETRIES 3
#define MQTT_RETRY_DELAY 2000  // 2 seconds between retries

// --- MQTT DATA PUBLISHING INTERVAL ---
#define MQTT_PUBLISH_INTERVAL 20000  // 20 seconds (matches current ESP-NOW interval)

// --- MQTT CLIENT IDS FOR EACH NODE ---
#define MQTT_CLIENT_ID_MAIN "mushroom_farm_main"
#define MQTT_CLIENT_ID_SENSOR "mushroom_farm_sensor"
#define MQTT_CLIENT_ID_RELAY "mushroom_farm_relay"

// --- MQTT SUBSCRIPTION TOPICS FOR MAIN ESP32 ---
#define MQTT_SUBSCRIBE_TOPICS_COUNT 2
static const char* MQTT_SUBSCRIBE_TOPICS[] = {
    MQTT_TOPIC_SENSORS_DATA,
    MQTT_TOPIC_RELAYS_STATUS
};

// --- MQTT SUBSCRIPTION QOS LEVELS ---
static const int MQTT_SUBSCRIBE_QOS[] = {
    MQTT_QOS_1,  // Sensor data - at least once
    MQTT_QOS_0   // Relay status - at most once
};

// --- HELPER FUNCTIONS ---

/**
 * @brief Get the current timestamp for MQTT messages
 * @return Current timestamp in seconds since epoch
 */
inline unsigned long getMqttTimestamp() {
    time_t now;
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        return millis() / 1000;  // Fallback to millis if NTP fails
    }
    time(&now);
    return now;
}

/**
 * @brief Get the current timestamp for MQTT messages (millis version)
 * @return Current timestamp in milliseconds
 */
inline unsigned long getMqttTimestampMillis() {
    return millis();
}

/**
 * @brief Get the current timestamp as ISO 8601 string
 * @param buffer Buffer to store the timestamp string
 * @param bufferSize Size of the buffer
 * @return Pointer to the buffer
 */
inline char* getMqttTimestampISO(char* buffer, size_t bufferSize) {
    time_t now;
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
        strftime(buffer, bufferSize, "%Y-%m-%dT%H:%M:%S%z", &timeinfo);
    } else {
        snprintf(buffer, bufferSize, "1970-01-01T00:00:00+0000");
    }
    return buffer;
}

#endif // MQTT_CONFIG_H