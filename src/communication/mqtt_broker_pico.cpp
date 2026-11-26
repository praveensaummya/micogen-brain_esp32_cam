#include "mqtt_broker_pico.h"
#include <ArduinoJson.h>
#include <time.h>
#include "wifi_manager.h"
#include "node_status.h"
#include "growing_config.h"
#include "supabase.h"
extern SupabaseClient supabase;

PicoMQTTBroker::PicoMQTTBroker(DataProcessor& processor) 
    : dataProcessor(processor), isInitialized(false), isBrokerRunning(false),
      lastUpdateTime(0), brokerPort(1883), clientId(MQTT_CLIENT_ID_MAIN), 
      mqtt(), ntpTimeAvailable(false), lastNtpSyncTime(0), storedRtcTime(0),
      storedTimeCallback(nullptr) {
}

bool PicoMQTTBroker::initialize(uint16_t port, const String& id) {
    if (isInitialized) {
        return true;
    }
    
    Serial.println("Initializing PicoMQTT Broker...");
    
    // Store settings
    this->brokerPort = port;
    this->clientId = id;
    
    // Configure WiFi for MQTT.
    // NOTE: The Wi-Fi lifecycle is owned entirely by wifi_manager::init(),
    // which starts WIFI_AP_STA + the farm softAP BEFORE this function runs
    // (setup() ordering). Here we only VERIFY the AP is up - we must never
    // call WiFi.mode() again because a stale-mode call can tear down the
    // farm network that both client nodes depend on.
    if (!FarmWiFi::isApUp()) {
        Serial.println("⚠️ Farm AP not up during broker init - attempting recovery");
        if (!FarmWiFi::init()) {
            Serial.println("❌ Failed to start WiFi AP");
            return false;
        }
    }
    
    Serial.printf("✅ WiFi AP ready: %s (SSID: %s)\n", 
                  WiFi.softAPIP().toString().c_str(), MQTT_BROKER_SSID);
    
    // Set up PicoMQTT server
    mqtt.begin();
    
    // Set up subscriptions with proper error handling
    bool sub1 = mqtt.subscribe(MQTT_TOPIC_SENSORS_DATA, [this](const char* topic, const char* payload) {
        handleSensorData(topic, payload);
    });
    
    bool sub2 = mqtt.subscribe(MQTT_TOPIC_SYSTEM_COMMANDS, [this](const char* topic, const char* payload) {
        handleSystemCommand(topic, payload);
    });
    
    // Subscribe to stored time from ESP8266 RTC (for fallback when NTP not available)
    bool sub3 = mqtt.subscribe(MQTT_TOPIC_TIME_STORED, [this](const char* topic, const char* payload) {
        handleStoredTime(topic, payload);
    });
    
    // Subscribe to fan status from ESP8266 fan controller
    bool sub4 = mqtt.subscribe(MQTT_TOPIC_FAN_STATUS, [this](const char* topic, const char* payload) {
        handleFanStatus(topic, payload);
    });
    
    // Subscribe to relay status confirmations from the ESP8266 actuator node.
    // Previously this topic had no consumer on the hub (dead flow) - now we
    // log every relay confirmation so control commands can be verified.
    bool sub5 = mqtt.subscribe(MQTT_TOPIC_RELAYS_STATUS, [this](const char* topic, const char* payload) {
        handleRelayStatus(topic, payload);
    });
    
    // Subscribe to relay schedule status (config confirmations from the
    // actuator node after its schedules are set or read back)
    bool sub6 = mqtt.subscribe(MQTT_TOPIC_RELAYS_SCHEDULE_STATUS, [this](const char* topic, const char* payload) {
        handleRelayScheduleStatus(topic, payload);
    });
    
    // Subscribe to full relay status (state, remaining pulse, schedule phase)
    bool sub6b = mqtt.subscribe(MQTT_TOPIC_RELAYS_STATUS_FULL, [this](const char* topic, const char* payload) {
        JsonDocument doc;
        if (deserializeJson(doc, payload)) {
            Serial.printf("📊 Full relay status (raw): %s\n", payload);
            return;
        }
        Serial.println("=== Relay Full Status ===");
        for (JsonObject r : doc["relays"].as<JsonArray>()) {
            uint8_t idx = r["index"];
            bool state = r["state"];
            unsigned long rem = r["remaining_ms"];
            const char* phase = r["schedule"]["phase"];
            bool sched = r["schedule"]["enabled"];
            Serial.printf("  Relay %u: %s | remaining=%lums | sched=%s (%s)\n",
                          idx, state ? "ON" : "OFF", rem, sched ? "enabled" : "disabled", phase);
        }
        Serial.println("========================");
    });
    
    // Subscribe to the sensor node's LWT status (retained
    // "connected"/"disconnected" - detects sensor node death)
    bool sub7 = mqtt.subscribe(MQTT_TOPIC_SENSORS_STATUS, [this](const char* topic, const char* payload) {
        handleSensorStatus(topic, payload);
    });
    
    // Subscribe to dashboard growing-conditions config (optimal setpoints)
    bool sub8 = mqtt.subscribe(MQTT_TOPIC_CONFIG_OPTIMAL, [this](const char* topic, const char* payload) {
        handleConfigOptimal(topic, payload);
    });
    
    if (!sub1 || !sub2 || !sub3 || !sub4 || !sub5 || !sub6 || !sub7 || !sub8) {
        Serial.println("❌ Failed to subscribe to topics");
        return false;
    }
    
    isInitialized = true;
    isBrokerRunning = true;
    lastUpdateTime = millis();
    
    Serial.println("✅ PicoMQTT Broker initialized successfully");
    
    // Publish initial system status
    publishSystemStatus("broker_started");
    
    return true;
}

void PicoMQTTBroker::update() {
    if (!isInitialized || !isBrokerRunning) {
        return;
    }

    // Call PicoMQTT loop to handle connections and messages
    mqtt.loop();

    // Check for connection issues periodically
    static unsigned long lastConnectionCheck = 0;
    if (millis() - lastConnectionCheck > 5000) {
        lastConnectionCheck = millis();
        
        // Check WiFi AP status
        if (WiFi.softAPIP() == IPAddress(0, 0, 0, 0)) {
            Serial.println("⚠️ WiFi AP connection lost, attempting to restart...");
            bool apRestarted = WiFi.softAP(MQTT_BROKER_SSID, MQTT_BROKER_PASSWORD);
            if (!apRestarted) {
                Serial.println("❌ Failed to restart WiFi AP");
                isBrokerRunning = false;
                return;
            }
            Serial.println("✅ WiFi AP restarted successfully");
        }
    }

    lastUpdateTime = millis();
}

bool PicoMQTTBroker::isRunning() const {
    return isBrokerRunning && isInitialized;
}

String PicoMQTTBroker::getStatusString() const {
    String status = "=== PicoMQTT Broker Status ===\n";
    status += "Initialized: " + String(isInitialized ? "Yes" : "No") + "\n";
    status += "Running: " + String(isBrokerRunning ? "Yes" : "No") + "\n";
    status += "Client ID: " + clientId + "\n";
    status += "Broker Port: " + String(brokerPort) + "\n";
    status += "WiFi AP IP: " + WiFi.softAPIP().toString() + "\n";
    status += "Last Update: " + String(lastUpdateTime) + "ms\n";
    return status;
}

bool PicoMQTTBroker::publishRelayStatusInternal(const String& status) {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }
    
    JsonDocument doc;
    doc["status"] = status;
    doc["client_id"] = clientId;
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish using PicoMQTT
    bool success = mqtt.publish(MQTT_TOPIC_RELAYS_STATUS, payload.c_str());
    
    if (success) {
        Serial.println("Relay status published to MQTT");
    } else {
        Serial.println("Failed to publish relay status to MQTT");
    }
    
    return success;
}

bool PicoMQTTBroker::publishRelayStatusExternal(const String& status) {
    return publishRelayStatusInternal(status);
}

bool PicoMQTTBroker::publishRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }

    // Create relay command JSON (same format as ESP8266 client expects)
    JsonDocument doc;
    doc["relay_index"] = relayIndex;
    doc["duration_ms"] = durationMs;
    doc["command"] = command;
    doc["timestamp"] = getMqttTimestamp();

    String payload;
    serializeJson(doc, payload);

    // Publish to the CONTROL topic (where ESP8266 client is subscribed)
    bool success = mqtt.publish(MQTT_TOPIC_RELAYS_CONTROL, payload.c_str());

    if (success) {
        Serial.printf("✅ Relay command published to MQTT control topic: index=%u, duration=%ums, cmd=%u\n",
                     relayIndex, durationMs, command);
    } else {
        Serial.println("❌ Failed to publish relay command to MQTT control topic");
    }

    return success;
}

bool PicoMQTTBroker::publishFanCommand(uint8_t fanIndex, uint8_t speed) {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }

    // Create fan command JSON: {"fan": 1, "speed": 75}
    JsonDocument doc;
    doc["fan"] = fanIndex;  // 1, 2, or 255 for all
    doc["speed"] = constrain(speed, 0, 100);

    String payload;
    serializeJson(doc, payload);

    // Publish to the fan CONTROL topic (where ESP8266 fan controller is subscribed)
    bool success = mqtt.publish(MQTT_TOPIC_FAN_CONTROL, payload.c_str(), MQTT_QOS_1);

    if (success) {
        Serial.printf("✅ Fan command published: fan=%u, speed=%u%%\n", fanIndex, speed);
    } else {
        Serial.println("❌ Failed to publish fan command to MQTT");
    }

    return success;
}

bool PicoMQTTBroker::publishSystemStatus(const String& status) {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }
    
    JsonDocument doc;
    doc["status"] = status;
    doc["client_id"] = clientId;
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish using PicoMQTT
    bool success = mqtt.publish(MQTT_TOPIC_SYSTEM_STATUS, payload.c_str());
    
    if (success) {
        Serial.println("System status published to MQTT");
    } else {
        Serial.println("Failed to publish system status to MQTT");
    }
    
    return success;
}

PicoMQTT::ServerLocalSubscribe& PicoMQTTBroker::getServer() {
    return mqtt;
}

uint16_t PicoMQTTBroker::getBrokerPort() const {
    return brokerPort;
}

String PicoMQTTBroker::getClientId() const {
    return clientId;
}

unsigned long PicoMQTTBroker::getLastUpdateTime() const {
    return lastUpdateTime;
}

void PicoMQTTBroker::handleSensorData(const char* topic, const char* payload) {
    Serial.printf("📡 Received sensor data on topic: %s\n", topic);
    Serial.printf("📦 Payload size: %d bytes\n", strlen(payload));
    
    // Update last receive time
    lastReceiveTime = millis();
    
    // Mark the sensor node alive for the node status registry / CSV dataset
    NodeStatus::markSensorSeen();
    
    // Parse JSON payload
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (error) {
        Serial.printf("❌ Failed to parse sensor data JSON: %s\n", error.c_str());
        return;
    }
    
    // Extract sensor data
    sensor_data_t sensorData;
    sensorData.timestamp = doc["timestamp"].as<unsigned long>();
    sensorData.aht21_temperature = doc["aht21"]["temperature"].as<float>() - 6.0f;
    sensorData.aht21_humidity = doc["aht21"]["humidity"].as<float>() + 8.0f;
    if (sensorData.aht21_humidity > 100.0f) sensorData.aht21_humidity = 100.0f;
    sensorData.aht21_valid = doc["aht21"]["valid"].as<bool>();
    sensorData.dht22_temperature = doc["dht22"]["temperature"].as<float>();
    sensorData.dht22_humidity = doc["dht22"]["humidity"].as<float>();
    sensorData.dht22_valid = doc["dht22"]["valid"].as<bool>();
    // Soil Moisture v2: the farm node reports the raw ADC value (0-4095 on
    // its 12-bit ESP32 ADC; 0 = dry soil, 4095 = saturated soil) - no percent
    // conversion anymore. The wire key stays "soil_moisture".
    sensorData.soil_moisture_raw = doc["soil_moisture"].as<float>();
    sensorData.ds18b20_temp = doc["ds18b20_temp"].as<float>();
    sensorData.ens_tvoc = doc["ens"]["tvoc"].as<uint16_t>();
    sensorData.ens_eco2 = doc["ens"]["eco2"].as<uint16_t>();
    sensorData.ens_aqi = doc["ens"]["aqi"].as<uint8_t>();
    // LDR v2: raw ADC value + farm-derived light percentage (the digital 0/1
    // field was removed from the pipeline). Parsed as float.
    sensorData.ldr_light_percentage = doc["ldr"]["light_percentage"].as<float>();
    sensorData.ldr_raw_value = doc["ldr"]["raw_value"].as<float>();
    strcpy(sensorData.status, doc["status"].as<const char*>());
    
    // Process the sensor data
    dataProcessor.processData(sensorData);

    // Queue for Supabase cloud upload
    supabase.enqueue(sensorData);
    
    // Log received data
    Serial.printf("Processed sensor data - Temp: %.1f°C, Humidity: %.1f%%, Soil raw: %d\n",
                  sensorData.aht21_temperature, sensorData.aht21_humidity,
                  (int)sensorData.soil_moisture_raw);
    Serial.printf("DHT22: Temp: %.1f°C, Humidity: %.1f%%\n",
                  sensorData.dht22_temperature, sensorData.dht22_humidity);
    Serial.printf("DS18B20: Temp: %.1f°C\n", sensorData.ds18b20_temp);
    Serial.printf("ENS160: TVOC: %d, eCO2: %d, AQI: %d\n",
                  sensorData.ens_tvoc, sensorData.ens_eco2, sensorData.ens_aqi);
    Serial.printf("LDR: Light: %.1f%%, Raw: %.1f\n",
                  sensorData.ldr_light_percentage, sensorData.ldr_raw_value);
    Serial.printf("Status: %s\n", sensorData.status);
}

void PicoMQTTBroker::handleFanStatus(const char* topic, const char* payload) {
    Serial.printf("📡 Received fan status on topic: %s\n", topic);
    Serial.printf("📦 Payload: %s\n", payload);
    
    // Update last receive time
    lastReceiveTime = millis();
    
    // Parse JSON payload: {"fan1": {"target": 75, "rpm": 2100}, "fan2": {"target": 50, "rpm": 1400}}
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (error) {
        Serial.printf("❌ Failed to parse fan status JSON: %s\n", error.c_str());
        return;
    }
    
    // Extract fan1 data
    if (doc.containsKey("fan1")) {
        int fan1Target = doc["fan1"]["target"].as<int>();
        int fan1Rpm = doc["fan1"]["rpm"].as<int>();
        NodeStatus::setFan(1, fan1Target, fan1Rpm);
        Serial.printf("🌀 Fan1: Target=%d%%, RPM=%d\n", fan1Target, fan1Rpm);
    }
    
    // Extract fan2 data
    if (doc.containsKey("fan2")) {
        int fan2Target = doc["fan2"]["target"].as<int>();
        int fan2Rpm = doc["fan2"]["rpm"].as<int>();
        NodeStatus::setFan(2, fan2Target, fan2Rpm);
        Serial.printf("🌀 Fan2: Target=%d%%, RPM=%d\n", fan2Target, fan2Rpm);
    }
}

void PicoMQTTBroker::handleConfigOptimal(const char* topic, const char* payload) {
    Serial.printf("📡 Growing-conditions config on %s: %s\n", topic, payload);

    // {"get":true}  -> publish current setpoints on config/optimal/status
    // {"temp_min":..,"temp_max":..,"hum_min":..,"hum_max":..,
    //  "soil_min":..,"soil_max":..} -> validate, save to NVS, confirm
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
        Serial.printf("❌ Failed to parse config JSON: %s\n", error.c_str());
        return;
    }

    if (doc["get"].as<bool>()) {
        mqtt.publish(MQTT_TOPIC_CONFIG_OPTIMAL_STATUS, GrowingConfig::statusJson().c_str());
        return;
    }

    if (doc["temp_min"].is<float>() && doc["temp_max"].is<float>() &&
        doc["hum_min"].is<float>() && doc["hum_max"].is<float>() &&
        doc["soil_min"].is<float>() && doc["soil_max"].is<float>()) {
        bool ok = GrowingConfig::set(doc["temp_min"].as<float>(),
                                     doc["temp_max"].as<float>(),
                                     doc["hum_min"].as<float>(),
                                     doc["hum_max"].as<float>(),
                                     doc["soil_min"].as<float>(),
                                     doc["soil_max"].as<float>());
        if (ok) {
            // Confirm so the dashboard/cloud sees the persisted setpoints
            mqtt.publish(MQTT_TOPIC_CONFIG_OPTIMAL_STATUS, GrowingConfig::statusJson().c_str());
            Serial.println("💾 Growing conditions saved to NVS + confirmed on config/optimal/status");
        }
    } else {
        Serial.println("❌ Config message missing setpoint fields");
    }
}

void PicoMQTTBroker::handleSensorStatus(const char* topic, const char* payload) {
    // Sensor node LWT: plain-text payload "connected" / "disconnected"
    // (retained, so it also arrives on broker start if the sensor is up)
    Serial.printf("📡 Sensor node status on %s: %s\n", topic, payload);
    NodeStatus::setSensorLwt(strcmp(payload, "connected") == 0);
}

void PicoMQTTBroker::handleRelayStatus(const char* topic, const char* payload) {
    Serial.printf("📡 Received relay status on topic: %s\n", topic);
    Serial.printf("📦 Payload: %s\n", payload);
    
    // Parse JSON payload: {"relay_index": 0, "state": true, "timestamp": ...}
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (error) {
        Serial.printf("❌ Failed to parse relay status JSON: %s\n", error.c_str());
        return;
    }
    
    if (doc.containsKey("relay_index")) {
        uint8_t relayIndex = doc["relay_index"].as<uint8_t>();
        bool state = doc["state"].as<bool>();
        NodeStatus::setRelay(relayIndex, state);
        Serial.printf("✅ Relay confirmation: relay %u -> %s\n",
                      relayIndex, state ? "ON" : "OFF");
    } else {
        Serial.println("⚠️ Relay status message without 'relay_index' field");
    }
}

void PicoMQTTBroker::handleSystemCommand(const char* topic, const char* payload) {
    Serial.printf("📡 Received system command on topic: %s\n", topic);
    Serial.printf("📦 Command payload: %s\n", payload);
    
    // Parse command
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (error) {
        Serial.printf("❌ Failed to parse system command JSON: %s\n", error.c_str());
        return;
    }
    
    String command = doc["command"].as<String>();
    
    // Handle different commands
    if (command == "status_request") {
        publishSystemStatus("status_response");
    } else if (command == "relay_control") {
        // Handle relay control commands
        String relayId = doc["relay_id"].as<String>();
        String action = doc["action"].as<String>();
        
        Serial.printf("Relay control command: %s -> %s\n", relayId.c_str(), action.c_str());
        
        // Process relay control (this would integrate with your relay system)
        // For now, just publish status
        publishRelayStatusInternal("relay_controlled");
    }
}

bool PicoMQTTBroker::publishRelaySchedule(uint8_t relayIndex, bool enabled,
                                          uint32_t onMinutes, uint32_t offMinutes,
                                          uint8_t fanIndex, uint8_t fanSpeed,
                                          int startTime, int endTime) {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }

    // Schedule JSON understood by the ESP8266 actuator node:
    // {"relay": 0..7|255, "enabled": true, "on_min": n, "off_min": n,
    //  "fan": 0|1|2|255, "speed": 0..100}
    JsonDocument doc;
    doc["relay"] = relayIndex;
    doc["enabled"] = enabled;
    doc["on_min"] = onMinutes;
    doc["off_min"] = offMinutes;
    doc["fan"] = fanIndex;
    doc["speed"] = fanSpeed;
    doc["start_time"] = startTime;
    doc["end_time"] = endTime;
    doc["timestamp"] = getMqttTimestamp();

    String payload;
    serializeJson(doc, payload);

    bool success = mqtt.publish(MQTT_TOPIC_RELAYS_SCHEDULE, payload.c_str(), MQTT_QOS_1);

    if (success) {
        Serial.printf("✅ Relay schedule published: relay=%u enabled=%s on=%u min off=%u min fan=%u speed=%u%%\n",
                      relayIndex, enabled ? "true" : "false", onMinutes, offMinutes, fanIndex, fanSpeed);
    } else {
        Serial.println("❌ Failed to publish relay schedule to MQTT");
    }

    return success;
}

bool PicoMQTTBroker::requestRelaySchedules() {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }

    // {"get": true} asks the actuator node to publish its current configs
    // to mushroom_farm/relays/schedule/status
    bool success = mqtt.publish(MQTT_TOPIC_RELAYS_SCHEDULE, "{\"get\":true}");

    if (success) {
        Serial.println("✅ Schedule read request published to MQTT");
    } else {
        Serial.println("❌ Failed to publish schedule read request to MQTT");
    }

    return success;
}

void PicoMQTTBroker::handleRelayScheduleStatus(const char* topic, const char* payload) {
    Serial.printf("📡 Received relay schedule status on topic: %s\n", topic);
    Serial.printf("📦 Payload: %s\n", payload);

    // Update the node status registry so the CSV dataset and STATUS command
    // always reflect the schedules currently stored on the actuator node
    NodeStatus::setSchedulesFromJson(payload);
    logReceivedCommand("esp8266:relay_schedule_status", String(payload));
}

void PicoMQTTBroker::handleStoredTime(const char* topic, const char* payload) {
    Serial.printf("📡 Received stored time from ESP8266 on topic: %s\n", topic);
    Serial.printf("📦 Payload: %s\n", payload);
    
    // Parse JSON payload
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (error) {
        Serial.printf("❌ Failed to parse stored time JSON: %s\n", error.c_str());
        return;
    }
    
    // Extract unix_time field
    if (doc.containsKey("unix_time")) {
        storedRtcTime = doc["unix_time"].as<uint32_t>();
        Serial.printf("✅ Stored RTC time received: %lu\n", storedRtcTime);
        
        // Call the callback if set
        if (storedTimeCallback) {
            storedTimeCallback(storedRtcTime);
        }
    } else {
        Serial.println("❌ No 'unix_time' field in stored time message");
    }
}

bool PicoMQTTBroker::publishTimeSync(uint32_t unixTime) {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }
    
    // Create time sync JSON
    JsonDocument doc;
    doc["unix_time"] = unixTime;
    doc["source"] = "ntp";
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish to the TIME SYNC topic (where ESP8266 client receives time)
    bool success = mqtt.publish(MQTT_TOPIC_TIME_SYNC, payload.c_str());
    
    if (success) {
        Serial.printf("✅ Time sync published to MQTT: %lu\n", unixTime);
    } else {
        Serial.println("❌ Failed to publish time sync to MQTT");
    }
    
    return success;
}

bool PicoMQTTBroker::requestTimeFromRTC() {
    if (!isInitialized || !isBrokerRunning) {
        return false;
    }
    
    // Create time request JSON
    JsonDocument doc;
    doc["request"] = true;
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish to the TIME REQUEST topic
    bool success = mqtt.publish(MQTT_TOPIC_TIME_REQUEST, payload.c_str());
    
    if (success) {
        Serial.println("✅ Time request published to MQTT (requesting RTC time from ESP8266)");
    } else {
        Serial.println("❌ Failed to publish time request to MQTT");
    }
    
    return success;
}

bool PicoMQTTBroker::isNtpTimeAvailable() const {
    return ntpTimeAvailable;
}

uint32_t PicoMQTTBroker::getCurrentUnixTime() const {
    time_t now;
    if (ntpTimeAvailable && time(&now) > 0) {
        return static_cast<uint32_t>(now);
    }
    // Fallback to stored RTC time if available
    if (storedRtcTime > 0) {
        return storedRtcTime;
    }
    // Last resort: return 0
    return 0;
}

void PicoMQTTBroker::setStoredTimeCallback(void (*callback)(uint32_t unixTime)) {
    storedTimeCallback = callback;
}