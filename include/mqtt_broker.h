#ifndef MQTT_BROKER_H
#define MQTT_BROKER_H

#include <Arduino.h>
#include <WiFi.h>
#include "sensor_data.h"
#include "relay_command.h"
#include "mqtt_config.h"
#include "config.h"
#include "sMQTTBroker.h"
#include "sMQTTClient.h"

/**
 * @brief MQTT Broker class for the main ESP32
 * @details Manages MQTT broker functionality and client communication
 */
class MQTTBroker : public sMQTTBrokerWithoutEvent {
private:
    bool isInitialized;
    bool isConnected;
    unsigned long lastConnectTime;
    unsigned long lastPublishTime;
    unsigned long lastReconnectAttempt;
    
    // Static instance pointer for callbacks
    static MQTTBroker* instance;
    
    // Callback data pointers
    static sensor_data_t* g_receivedData;
    static bool* g_dataReceived;
    static unsigned long* g_lastDataTime;
    
    
    // MQTT callback functions
    static void onMqttConnect(char* topic, byte* payload, unsigned int length);
    static void onMqttMessage(char* topic, byte* payload, unsigned int length);
    static void onMqttDisconnect();
    
    // Internal methods
    void connectToBroker();
    void publishSystemStatus();
    void publishRelayStatus(uint8_t relayIndex, bool state);
    bool parseRelayCommand(const char* payload, size_t len, RelayCommand& command);
    bool validateSensorData(const sensor_data_t& data);
    
public:
    MQTTBroker();
    
    /**
     * @brief Initialize MQTT broker
     * @return true if initialization successful, false otherwise
     */
    bool initialize();
    
    /**
     * @brief Update MQTT broker (handle connections, publishing, etc.)
     */
    void update();
    
    /**
     * @brief Check if MQTT broker is connected
     * @return true if connected, false otherwise
     */
    bool isConnectedToBroker() const;
    
    /**
     * @brief Get connection status string
     * @return Status information string
     */
    String getStatusString() const;
    
    /**
     * @brief Publish sensor data to MQTT broker
     * @param sensorData Sensor data to publish
     * @return true if publish successful, false otherwise
     */
    bool publishSensorData(const sensor_data_t& sensorData);
    
    /**
     * @brief Send relay command via MQTT
     * @param relayIndex Relay index (0-7) or 255 for all
     * @param durationMs Duration in milliseconds (0 = turn off)
     * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
     * @return true if command sent successfully
     */
    bool sendRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command);
    
    /**
     * @brief Send relay command to broadcast address
     * @param relayIndex Relay index (0-7) or 255 for all
     * @param durationMs Duration in milliseconds (0 = turn off)
     * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
     * @return true if command sent successfully
     */
    bool broadcastRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command);
    
    /**
     * @brief Set callback data pointers for static callback function
     * @param data pointer to sensor data structure
     * @param received pointer to data received flag
     * @param lastTime pointer to last data time
     */
    void setCallbackData(sensor_data_t* data, bool* received, unsigned long* lastTime);
    
    /**
     * @brief Get the current connection status
     * @return true if connected, false otherwise
     */
    bool isReady() const;
    
    /**
     * @brief Get the MQTT client instance
     * @return Reference to sMQTTClient
     */
    sMQTTClient& getClient();
    
    /**
     * @brief Get the expected data structure size
     * @return size in bytes
     */
    size_t getExpectedDataSize() const;
    
    /**
     * @brief Check and fix connection issues
     * @return true if connection is healthy
     */
    bool checkAndFixConnection();
    
    /**
     * @brief Publish a system status message
     * @param status Status message
     */
    void publishSystemStatus(const String& status);
    
    /**
     * @brief Get the last connection time
     * @return Last connection timestamp
     */
    unsigned long getLastConnectTime() const;
    
    /**
     * @brief Get the last publish time
     * @return Last publish timestamp
     */
    unsigned long getLastPublishTime() const;
};

#endif // MQTT_BROKER_H