#include "../include/mqtt_broker.h"
#include "../include/relay_command.h"
#include <ArduinoJson.h>
#include <time.h>

// Static member variables
MQTTBroker* MQTTBroker::instance = nullptr;
sensor_data_t* MQTTBroker::g_receivedData = nullptr;
bool* MQTTBroker::g_dataReceived = nullptr;
unsigned long* MQTTBroker::g_lastDataTime = nullptr;

MQTTBroker::MQTTBroker()
    : isInitialized(false),
      isConnected(false),
      lastConnectTime(0),
      lastPublishTime(0),
      lastReconnectAttempt(0) {
    // Set the static instance pointer
    instance = this;
}

bool MQTTBroker::initialize() {
    if (isInitialized) {
        return true;
    }
    
    Serial.println("Initializing MQTT Broker...");
    
    // Configure WiFi mode for MQTT (Dual mode: STA + AP)
    WiFi.mode(WIFI_AP_STA);
    
    // Connect to WiFi router for internet access
    Serial.println("Connecting to WiFi router...");
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    
    // Wait for connection (with timeout)
    unsigned long startTime = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startTime < 10000) {
        delay(500);
        Serial.print(".");
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\n✅ WiFi router connected!");
        Serial.println("Router IP: " + WiFi.localIP().toString());
        Serial.println("SSID: " + String(WIFI_SSID));
    } else {
        Serial.println("\n⚠️ WiFi router connection failed, continuing in AP mode only");
    }
    
    // Set up Access Point for sensor clients to connect to broker
    Serial.println("Setting up WiFi Access Point for sensor clients...");
    WiFi.softAP(MQTT_BROKER_SSID, MQTT_BROKER_PASSWORD);
    
    // Wait for AP to be ready
    delay(1000);
    
    Serial.println("✅ WiFi AP started:");
    Serial.println("AP SSID: " + String(MQTT_BROKER_SSID));
    Serial.println("AP Password: " + String(MQTT_BROKER_PASSWORD));
    Serial.println("AP IP: " + WiFi.softAPIP().toString());
    Serial.println("Router IP: " + WiFi.localIP().toString());
    
    // Initialize sMQTTBroker as a listening broker
    if (!sMQTTBrokerWithoutEvent::init(MQTT_BROKER_PORT, true)) {
        Serial.println("Failed to initialize sMQTTBroker");
        return false;
    }
    
    Serial.println("MQTT Broker listening on port " + String(MQTT_BROKER_PORT));
    Serial.println("Clients can connect to: " + WiFi.softAPIP().toString() + ":" + String(MQTT_BROKER_PORT));
    
    isInitialized = true;
    Serial.println("MQTT Broker initialized successfully");
    
    return true;
}

void MQTTBroker::update() {
    if (!isInitialized) {
        return;
    }
    
    // Call parent update method
    sMQTTBrokerWithoutEvent::update();
    
    // Handle reconnection logic
    if (!isConnected && (millis() - lastReconnectAttempt > MQTT_RECONNECT_DELAY)) {
        connectToBroker();
        lastReconnectAttempt = millis();
    }
    
    // Publish system status periodically
    if (isConnected && (millis() - lastPublishTime > MQTT_PUBLISH_INTERVAL)) {
        publishSystemStatus();
        lastPublishTime = millis();
    }
}

bool MQTTBroker::isConnectedToBroker() const {
    return isConnected;
}

String MQTTBroker::getStatusString() const {
    String status = "=== MQTT Broker Status ===\n";
    status += "Initialized: " + String(isInitialized ? "Yes" : "No") + "\n";
    status += "Connected: " + String(isConnected ? "Yes" : "No") + "\n";
    status += "Client ID: " + String(MQTT_CLIENT_ID_MAIN) + "\n";
    status += "Broker: " + String(MQTT_BROKER_IP) + ":" + String(MQTT_BROKER_PORT) + "\n";
    status += "Last Connect: " + String(lastConnectTime) + "ms\n";
    status += "Last Publish: " + String(lastPublishTime) + "ms\n";
    return status;
}

bool MQTTBroker::publishSensorData(const sensor_data_t& sensorData) {
    if (!isConnected) {
        return false;
    }
    
    // Create JSON payload
    StaticJsonDocument<512> doc;
    doc["timestamp"] = sensorData.timestamp;
    doc["aht21"]["temperature"] = sensorData.aht21_temperature;
    doc["aht21"]["humidity"] = sensorData.aht21_humidity;
    doc["aht21"]["valid"] = sensorData.aht21_valid;
    doc["dht22"]["temperature"] = sensorData.dht22_temperature;
    doc["dht22"]["humidity"] = sensorData.dht22_humidity;
    doc["dht22"]["valid"] = sensorData.dht22_valid;
    doc["soil_moisture"] = sensorData.soil_moisture;
    doc["ds18b20_temp"] = sensorData.ds18b20_temp;
    doc["ens"]["tvoc"] = sensorData.ens_tvoc;
    doc["ens"]["eco2"] = sensorData.ens_eco2;
    doc["ens"]["aqi"] = sensorData.ens_aqi;
    doc["ldr"]["light_percentage"] = sensorData.ldr_light_percentage;
    doc["ldr"]["raw_value"] = sensorData.ldr_raw_value;
    doc["ldr"]["digital_value"] = sensorData.ldr_digital_value;
    doc["status"] = sensorData.status;
    
    // Serialize JSON
    String payload;
    serializeJson(doc, payload);
    
    // Publish to MQTT using sMQTTBroker
    sMQTTBrokerWithoutEvent::publish(MQTT_TOPIC_SENSORS_DATA, payload.c_str(), 0, true);
    
    lastPublishTime = millis();
    return true;
}

bool MQTTBroker::sendRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    if (!isConnected) {
        return false;
    }
    
    // Create relay command JSON
    StaticJsonDocument<128> doc;
    doc["relay_index"] = relayIndex;
    doc["duration_ms"] = durationMs;
    doc["command"] = command;
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish using sMQTTBroker
    sMQTTBrokerWithoutEvent::publish(MQTT_TOPIC_RELAYS_CONTROL, payload.c_str(), 0, false);
    
    return true;
}

bool MQTTBroker::broadcastRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    return sendRelayCommand(relayIndex, durationMs, command);
}

void MQTTBroker::setCallbackData(sensor_data_t* data, bool* received, unsigned long* lastTime) {
    g_receivedData = data;
    g_dataReceived = received;
    g_lastDataTime = lastTime;
}

bool MQTTBroker::isReady() const {
    return isInitialized && isConnected;
}

sMQTTClient& MQTTBroker::getClient() {
    // Note: sMQTTBroker doesn't provide direct access to clients in the same way
    // This is a placeholder - you may need to implement client access differently
    // For now, we'll create a static dummy client, but this should be implemented properly
    // based on your specific needs
    static WiFiClient dummyWiFiClient;
    static sMQTTClient dummyClient(nullptr, dummyWiFiClient);
    return dummyClient;
}

size_t MQTTBroker::getExpectedDataSize() const {
    return sizeof(sensor_data_t);
}

bool MQTTBroker::checkAndFixConnection() {
    if (!isConnected) {
        connectToBroker();
        return false;
    }
    return true;
}

void MQTTBroker::publishSystemStatus(const String& status) {
    if (!isConnected) {
        return;
    }
    
    StaticJsonDocument<256> doc;
    doc["status"] = status;
    doc["client_id"] = MQTT_CLIENT_ID_MAIN;
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish using sMQTTBroker
    sMQTTBrokerWithoutEvent::publish(MQTT_TOPIC_SYSTEM_STATUS, payload.c_str(), 0, false);
}

unsigned long MQTTBroker::getLastConnectTime() const {
    return lastConnectTime;
}

unsigned long MQTTBroker::getLastPublishTime() const {
    return lastPublishTime;
}

// Static callback functions
void MQTTBroker::onMqttConnect(char* topic, byte* payload, unsigned int length) {
    Serial.println("MQTT Connected");
    
    // Use the instance to access member variables
    if (instance != nullptr) {
        instance->isConnected = true;
        instance->lastConnectTime = millis();
        
        // Subscribe to topics (handled by sMQTTBroker automatically)
        
        // Publish connection status
        StaticJsonDocument<128> doc;
        doc["status"] = "connected";
        doc["client_id"] = MQTT_CLIENT_ID_MAIN;
        doc["timestamp"] = getMqttTimestamp();
        
        String payload;
        serializeJson(doc, payload);
        instance->sMQTTBrokerWithoutEvent::publish(MQTT_TOPIC_SYSTEM_STATUS, payload.c_str(), 0, false);
    }
}

void MQTTBroker::onMqttDisconnect() {
    Serial.println("MQTT Disconnected");
    
    // Use the instance to access member variables
    if (instance != nullptr) {
        instance->isConnected = false;
    }
}

// Note: sMQTTBroker doesn't have these callback methods
// void MQTTBroker::onMqttSubscribe(uint16_t packetId, uint8_t qos) {
//     Serial.println("MQTT Subscribed to topic");
// }

// void MQTTBroker::onMqttUnsubscribe(uint16_t packetId) {
//     Serial.println("MQTT Unsubscribed");
// }

void MQTTBroker::onMqttMessage(char* topic, byte* payload, unsigned int length) {
    Serial.printf("MQTT Message received on topic: %s\n", topic);
    
    if (strcmp(topic, MQTT_TOPIC_SENSORS_DATA) == 0) {
        // Parse sensor data
        StaticJsonDocument<512> doc;
        DeserializationError error = deserializeJson(doc, payload, length);
        
        if (error) {
            Serial.println("Failed to parse sensor data JSON");
            return;
        }
        
        // Extract sensor data
        if (g_receivedData != nullptr) {
            g_receivedData->timestamp = doc["timestamp"].as<unsigned long>();
            g_receivedData->aht21_temperature = doc["aht21"]["temperature"].as<float>();
            g_receivedData->aht21_humidity = doc["aht21"]["humidity"].as<float>();
            g_receivedData->aht21_valid = doc["aht21"]["valid"].as<bool>();
            g_receivedData->dht22_temperature = doc["dht22"]["temperature"].as<float>();
            g_receivedData->dht22_humidity = doc["dht22"]["humidity"].as<float>();
            g_receivedData->dht22_valid = doc["dht22"]["valid"].as<bool>();
            g_receivedData->soil_moisture = doc["soil_moisture"].as<float>();
            g_receivedData->ds18b20_temp = doc["ds18b20_temp"].as<float>();
            g_receivedData->ens_tvoc = doc["ens"]["tvoc"].as<uint16_t>();
            g_receivedData->ens_eco2 = doc["ens"]["eco2"].as<uint16_t>();
            g_receivedData->ens_aqi = doc["ens"]["aqi"].as<uint8_t>();
            g_receivedData->ldr_light_percentage = doc["ldr"]["light_percentage"].as<float>();
            g_receivedData->ldr_raw_value = doc["ldr"]["raw_value"].as<int>();
            g_receivedData->ldr_digital_value = doc["ldr"]["digital_value"].as<int>();
            strcpy(g_receivedData->status, doc["status"].as<const char*>());
            
            if (g_dataReceived != nullptr) {
                *g_dataReceived = true;
            }
            if (g_lastDataTime != nullptr) {
                *g_lastDataTime = millis();
            }
            
            Serial.println("Sensor data received via MQTT");
        }
    } else if (strcmp(topic, MQTT_TOPIC_RELAYS_STATUS) == 0) {
        Serial.println("Relay status update received");
    }
}

// Note: sMQTTBroker doesn't have this callback method
// void MQTTBroker::onMqttPublish(uint16_t packetId) {
//     Serial.printf("MQTT Publish acknowledged, packet ID: %d\n", packetId);
// }

void MQTTBroker::connectToBroker() {
    Serial.println("Connecting to MQTT broker...");
    
    // sMQTTBroker is already initialized, just set connected flag
    isConnected = true;
    lastConnectTime = millis();
    
    // Publish connection status
    publishSystemStatus("connected");
}

void MQTTBroker::publishSystemStatus() {
    if (!isConnected) {
        return;
    }
    
    StaticJsonDocument<256> doc;
    doc["status"] = "operational";
    doc["client_id"] = MQTT_CLIENT_ID_MAIN;
    doc["timestamp"] = getMqttTimestamp();
    doc["uptime"] = millis() / 1000;
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish using sMQTTBroker
    sMQTTBrokerWithoutEvent::publish(MQTT_TOPIC_SYSTEM_STATUS, payload.c_str(), 0, false);
}

void MQTTBroker::publishRelayStatus(uint8_t relayIndex, bool state) {
    if (!isConnected) {
        return;
    }
    
    StaticJsonDocument<128> doc;
    doc["relay_index"] = relayIndex;
    doc["state"] = state;
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish using sMQTTBroker
    sMQTTBrokerWithoutEvent::publish(MQTT_TOPIC_RELAYS_STATUS, payload.c_str(), 0, false);
}

bool MQTTBroker::parseRelayCommand(const char* payload, size_t len, RelayCommand& command) {
    StaticJsonDocument<128> doc;
    DeserializationError error = deserializeJson(doc, payload, len);
    
    if (error) {
        return false;
    }
    
    command.relayIndex = doc["relay_index"].as<uint8_t>();
    command.durationMs = doc["duration_ms"].as<uint32_t>();
    command.command = doc["command"].as<uint8_t>();
    
    // Calculate checksum for validation
    command.magic = MAGIC_BYTE;
    command.checksum = calculateRelayCommandChecksum(&command);
    
    return validateRelayCommand(&command);
}

bool MQTTBroker::validateSensorData(const sensor_data_t& data) {
    // Basic validation - check if values are within reasonable ranges
    if (data.aht21_temperature < -40.0f || data.aht21_temperature > 85.0f) return false;
    if (data.aht21_humidity < 0.0f || data.aht21_humidity > 100.0f) return false;
    if (data.dht22_temperature < -40.0f || data.dht22_temperature > 85.0f) return false;
    if (data.dht22_humidity < 0.0f || data.dht22_humidity > 100.0f) return false;
    if (data.soil_moisture < 0.0f || data.soil_moisture > 100.0f) return false;
    if (data.ds18b20_temp < -55.0f || data.ds18b20_temp > 125.0f) return false;
    
    return true;
}